#include "storage_consola.h"

#define VALOR_BLOQUE_LIBRE 0x00000000
#define VALOR_FIN_CHECKPOINT 0x0FFFFFFF
#define VALOR_BLOQUE_RESERVADO 0x0FFFFFFE

static bool buscar_checkpoint(const char *nombre, uint32_t *indice, t_entrada_directorio *entrada);
static bool buscar_entrada_libre(uint32_t *indice);
static int convertir_hexadecimal(const char *texto, uint8_t *buffer, size_t capacidad);
static bool liberar_cadena_fat(FILE *archivo, uint32_t primer_bloque);
static bool obtener_cantidad_bytes(const char *texto, uint32_t *cantidad);
static void ejecutar_comando(char *linea);
static void comando_info(void);
static void comando_ls(void);
static void comando_cat(char *nombre, char *cantidad);
static void comando_write(char *nombre, char *contenido_hex);
static void comando_rm(char *nombre);

void *iniciar_consola(void *arg) {
    (void) arg;

    while (true) {
        char *linea = readline("storage> ");

        if (linea == NULL) {
            break;
        }

        if (linea[0] != '\0') {
            add_history(linea);
            ejecutar_comando(linea);
        }

        free(linea);
    }

    return NULL;
}

static void ejecutar_comando(char *linea) {
    char *comando = strtok(linea, " \t");
    char *argumento1 = strtok(NULL, " \t");
    char *argumento2 = strtok(NULL, " \t");

    if (comando == NULL) {
        return;
    }

    pthread_mutex_lock(&mutex_filesystem);

    if (strcmp(comando, "INFO") == 0) {
        comando_info();
    } else if (strcmp(comando, "LS") == 0) {
        comando_ls();
    } else if (strcmp(comando, "CAT") == 0) {
        comando_cat(argumento1, argumento2);
    } else if (strcmp(comando, "WRITE") == 0) {
        comando_write(argumento1, argumento2);
    } else if (strcmp(comando, "RM") == 0) {
        comando_rm(argumento1);
    } else {
        printf("Comando desconocido\n");
    }

    pthread_mutex_unlock(&mutex_filesystem);
}

static void comando_info(void) {
    t_superbloque superbloque;

    if (archivo_filesystem == NULL || fseek(archivo_filesystem, 0, SEEK_SET) != 0 || !deserializar_superbloque(archivo_filesystem, &superbloque)) {
        printf("Error leyendo el superbloque\n");
        return;
    }

    if (memcmp(superbloque.firma, FIRMA_FILESYSTEM, TAM_FIRMA_FILESYSTEM) != 0) {
        printf("Filesystem invalido\n");
        return;
    }

    printf("Firma: %.*s\n", TAM_FIRMA_FILESYSTEM, superbloque.firma);
    printf("Tamaño de bloque: %u\n", superbloque.tam_bloque);
    printf("Cantidad de bloques: %u\n", superbloque.cant_bloques);
    printf("Bloques de directorio: %u\n", superbloque.bloques_directorio);
}

static void comando_ls(void) {
    for (uint32_t i = 0; i < cantidad_entradas_directorio(); i++) {
        t_entrada_directorio entrada;

        if (!leer_entrada_directorio(archivo_filesystem, i, &entrada)) {
            printf("Error leyendo el directorio\n");
            return;
        }

        if (entrada.estado == 1) {
            printf("%s - %u bytes - primer bloque: %u\n", entrada.nombre, entrada.tam_checkpoint, entrada.primer_bloque_datos);
        }
    }
}

static void comando_cat(char *nombre, char *cantidad_texto) {
    uint32_t indice;
    uint32_t cantidad_solicitada;
    t_entrada_directorio entrada;

    if (nombre == NULL || cantidad_texto == NULL) {
        printf("Uso: CAT <CheckpointName> <cantBytes>\n");
        return;
    }

    if (!obtener_cantidad_bytes(cantidad_texto, &cantidad_solicitada)) {
        printf("Cantidad de bytes invalida\n");
        return;
    }

    if (!buscar_checkpoint(nombre, &indice, &entrada)) {
        printf("Checkpoint inexistente: %s\n", nombre);
        return;
    }

    uint32_t cantidad_a_leer = cantidad_solicitada;

    if (cantidad_a_leer > entrada.tam_checkpoint) {
        cantidad_a_leer = entrada.tam_checkpoint;
    }

    if (cantidad_a_leer == 0) {
        printf("\n");
        return;
    }

    uint8_t *buffer = malloc((size_t) configuracion.tam_bloque);

    if (buffer == NULL) {
        printf("No se pudo reservar memoria\n");
        return;
    }

    uint32_t bloque_actual = entrada.primer_bloque_datos;
    uint32_t bytes_restantes = cantidad_a_leer;
    uint32_t bloques_visitados = 0;

    while (bytes_restantes > 0) {
        if (bloque_actual >= (uint32_t) configuracion.cant_bloques || bloques_visitados >= (uint32_t) configuracion.cant_bloques) {
            printf("Cadena FAT invalida\n");
            free(buffer);
            return;
        }

        if (!leer_bloque_datos(archivo_filesystem, bloque_actual, buffer)) {
            printf("Error leyendo el bloque de datos\n");
            free(buffer);
            return;
        }

        log_info(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", entrada.nombre, bloque_actual);

        uint32_t bytes_del_bloque = bytes_restantes;

        if (bytes_del_bloque > (uint32_t) configuracion.tam_bloque) {
            bytes_del_bloque = (uint32_t) configuracion.tam_bloque;
        }

        for (uint32_t i = 0; i < bytes_del_bloque; i++) {
            printf("%02X ", buffer[i]);
        }

        printf("\n");

        bytes_restantes -= bytes_del_bloque;

        if (bytes_restantes == 0) {
            break;
        }

        uint32_t siguiente;

        if (!leer_entrada_fat(archivo_filesystem, bloque_actual, &siguiente)) {
            printf("Error leyendo la FAT\n");
            free(buffer);
            return;
        }

        if (siguiente == VALOR_FIN_CHECKPOINT || siguiente == VALOR_BLOQUE_LIBRE || siguiente == VALOR_BLOQUE_RESERVADO) {
            printf("Cadena FAT incompleta o invalida\n");
            free(buffer);
            return;
        }

        bloque_actual = siguiente;
        bloques_visitados++;
    }

    free(buffer);
}

static void comando_write(char *nombre, char *contenido_hex) {
    if (nombre == NULL || contenido_hex == NULL) {
        printf("Uso: WRITE <CheckpointName> <hexaContent>\n");
        return;
    }

    size_t longitud_nombre = strlen(nombre);

    if (longitud_nombre == 0 || longitud_nombre >= TAM_NOMBRE_CHECKPOINT) {
        printf("Nombre de checkpoint invalido\n");
        return;
    }

    uint8_t contenido[20];

    int cantidad_bytes = convertir_hexadecimal(contenido_hex, contenido, sizeof(contenido));

    if (cantidad_bytes < 0) {
        printf("Contenido hexadecimal invalido\n");
        return;
    }

    uint32_t indice_directorio;
    t_entrada_directorio entrada_anterior;
    bool existe = buscar_checkpoint(nombre, &indice_directorio, &entrada_anterior);

    if (!existe && !buscar_entrada_libre(&indice_directorio)) {
        printf("No hay entradas libres en el directorio\n");
        return;
    }

    uint32_t bloque = buscar_bloque_libre_fat(archivo_filesystem);

    if (bloque == UINT32_MAX) {
        printf("No hay bloques libres\n");
        return;
    }

    uint8_t *buffer = calloc(1, (size_t) configuracion.tam_bloque);

    if (buffer == NULL) {
        printf("No se pudo reservar memoria\n");
        return;
    }

    memcpy(buffer, contenido, (size_t) cantidad_bytes);

    if (!escribir_bloque_datos(archivo_filesystem, bloque, buffer)) {
        printf("Error escribiendo el bloque de datos\n");
        free(buffer);
        return;
    }

    free(buffer);

    escribir_entrada_fat(archivo_filesystem, bloque, VALOR_FIN_CHECKPOINT);

    t_entrada_directorio nueva_entrada = {
        .estado = 1,
        .nombre = {0},
        .tam_checkpoint = (uint32_t) cantidad_bytes,
        .primer_bloque_datos = bloque
    };

    memcpy(nueva_entrada.nombre, nombre, longitud_nombre);

    if (!escribir_entrada_directorio(archivo_filesystem, indice_directorio, &nueva_entrada)) {
        printf("Error escribiendo la entrada del directorio\n");
        escribir_entrada_fat(archivo_filesystem, bloque, VALOR_BLOQUE_LIBRE);
        return;
    }

    if (existe && !liberar_cadena_fat(archivo_filesystem, entrada_anterior.primer_bloque_datos)) {
        printf("Advertencia: no se pudo liberar la cadena anterior\n");
    }

    fflush(archivo_filesystem);

    printf("Checkpoint escrito: %s (%d bytes)\n", nombre, cantidad_bytes);
}

static void comando_rm(char *nombre) {
    uint32_t indice;
    t_entrada_directorio entrada;

    if (nombre == NULL) {
        printf("Uso: RM <CheckpointName>\n");
        return;
    }

    if (!buscar_checkpoint(nombre, &indice, &entrada)) {
        printf("Checkpoint inexistente: %s\n", nombre);
        return;
    }

    t_entrada_directorio entrada_libre = {0};

    if (!escribir_entrada_directorio(archivo_filesystem, indice, &entrada_libre)) {
        printf("No se pudo liberar la entrada del directorio\n");
        return;
    }

    if (!liberar_cadena_fat(archivo_filesystem, entrada.primer_bloque_datos)) {
        printf("No se pudo liberar la cadena FAT\n");
        return;
    }

    fflush(archivo_filesystem);

    printf("Checkpoint eliminado: %s\n", nombre);
}

static int valor_hexadecimal(char caracter) {
    if (caracter >= '0' && caracter <= '9') {
        return caracter - '0';
    }

    if (caracter >= 'A' && caracter <= 'F') {
        return caracter - 'A' + 10;
    }

    if (caracter >= 'a' && caracter <= 'f') {
        return caracter - 'a' + 10;
    }

    return -1;
}

static int convertir_hexadecimal(const char *texto, uint8_t *buffer, size_t capacidad) {
    size_t longitud = strlen(texto);

    if (longitud == 0 || longitud % 2 != 0 || longitud / 2 > capacidad) {
        return -1;
    }

    for (size_t i = 0; i < longitud / 2; i++) {
        int alto = valor_hexadecimal(texto[i * 2]);
        int bajo = valor_hexadecimal(texto[i * 2 + 1]);

        if (alto < 0 || bajo < 0) {
            return -1;
        }

        buffer[i] = (uint8_t) ((alto << 4) | bajo);
    }

    return (int) (longitud / 2);
}

static bool buscar_checkpoint(const char *nombre, uint32_t *indice, t_entrada_directorio *entrada) {
    for (uint32_t i = 0; i < cantidad_entradas_directorio(); i++) {
        t_entrada_directorio actual;

        if (!leer_entrada_directorio(archivo_filesystem, i, &actual)) {
            return false;
        }

        if (actual.estado == 1 && strncmp(actual.nombre, nombre, TAM_NOMBRE_CHECKPOINT) == 0) {
            *indice = i;
            *entrada = actual;
            return true;
        }
    }

    return false;
}

static bool buscar_entrada_libre(uint32_t *indice) {
    for (uint32_t i = 0; i < cantidad_entradas_directorio(); i++) {
        t_entrada_directorio entrada;

        if (!leer_entrada_directorio(archivo_filesystem, i, &entrada)) {
            return false;
        }

        if (entrada.estado == 0) {
            *indice = i;
            return true;
        }
    }

    return false;
}

static bool obtener_cantidad_bytes(const char *texto, uint32_t *cantidad) {
    char *fin;
    unsigned long valor;

    if (texto == NULL || texto[0] == '\0') {
        return false;
    }

    errno = 0;
    valor = strtoul(texto, &fin, 10);

    if (errno != 0 || *fin != '\0' || valor > UINT32_MAX) {
        return false;
    }

    *cantidad = (uint32_t) valor;
    return true;
}

static bool liberar_cadena_fat(FILE *archivo, uint32_t primer_bloque) {
    uint32_t bloque_actual = primer_bloque;
    uint32_t bloques_visitados = 0;

    while (true) {
        if (bloque_actual >= (uint32_t) configuracion.cant_bloques || bloques_visitados >= (uint32_t) configuracion.cant_bloques) {
            return false;
        }

        uint32_t siguiente;

        if (!leer_entrada_fat(archivo, bloque_actual, &siguiente)) {
            return false;
        }

        escribir_entrada_fat(archivo, bloque_actual, VALOR_BLOQUE_LIBRE);

        if (siguiente == VALOR_FIN_CHECKPOINT) {
            return true;
        }

        if (siguiente == VALOR_BLOQUE_LIBRE || siguiente == VALOR_BLOQUE_RESERVADO || siguiente >= (uint32_t) configuracion.cant_bloques) {
            return false;
        }

        bloque_actual = siguiente;
        bloques_visitados++;
    }
}

