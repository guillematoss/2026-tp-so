#include "storage_filesystem.h"

static bool asegurar_directorio_storage(char *ruta);
static bool escribir_ceros(FILE *archivo, uint32_t cantidad);
static uint32_t calcular_bloques_fat(void);
static bool es_bloque_de_datos(uint32_t nro_bloque);

static bool buscar_checkpoint_fs(const char *nombre, uint32_t *indice, t_entrada_directorio *entrada);
static bool buscar_entrada_libre_fs(uint32_t *indice);
static bool obtener_cadena_fat(uint32_t primer_bloque, uint32_t **cadena_salida, uint32_t *cantidad_salida);
static bool bloque_en_lista(uint32_t *lista, uint32_t cantidad, uint32_t bloque);
static bool aplicar_asiento_en_filesystem(t_asiento_journal *asiento);

bool inicializar_filesystem(void) {
    if (!asegurar_directorio_storage(configuracion.path_storage)) {
        return false;
    }

    char ruta_filesystem[1024];
    snprintf(ruta_filesystem, sizeof(ruta_filesystem), "%s/filesystem.bin", configuracion.path_storage);

    archivo_filesystem = fopen(ruta_filesystem, "rb+");
    if (archivo_filesystem != NULL) {
        return true;
    }

    archivo_filesystem = fopen(ruta_filesystem, "wb+");
    if (archivo_filesystem == NULL) {
        return false;
    }

    uint32_t tam_bloque = (uint32_t) configuracion.tam_bloque;
    uint32_t cant_bloques = (uint32_t) configuracion.cant_bloques;
    uint32_t bloques_directorio = (uint32_t) configuracion.bloques_directorio;

    uint32_t bloques_fat = calcular_bloques_fat();
    uint32_t bytes_superbloque = TAM_FIRMA_FILESYSTEM + (3 * sizeof(uint32_t));

    //superbloque (Bloque 0) y padding
    t_superbloque superbloque = {
        .firma = FIRMA_FILESYSTEM,
        .tam_bloque = tam_bloque,
        .cant_bloques = cant_bloques,
        .bloques_directorio = bloques_directorio
    };

    if (!serializar_superbloque(archivo_filesystem, &superbloque)) {
        return false;
    }

    if (!escribir_ceros(archivo_filesystem, tam_bloque - bytes_superbloque)) {
        return false;
    }

    //tabla FAT y padding del último bloque de la FAT
    uint32_t bloques_reservados = 1 + bloques_fat + bloques_directorio;

    for (uint32_t bloque = 0; bloque < cant_bloques; bloque++) {
        uint32_t valor_fat = (bloque < bloques_reservados) ? VALOR_BLOQUE_RESERVADO : VALOR_BLOQUE_LIBRE;

        if (fwrite(&valor_fat, sizeof(uint32_t), 1, archivo_filesystem) != 1) {
            return false;
        }
    }

    uint32_t bytes_escritos_fat = cant_bloques * sizeof(uint32_t);
    uint32_t bytes_totales_fat = bloques_fat * tam_bloque;

    if (!escribir_ceros(archivo_filesystem, bytes_totales_fat - bytes_escritos_fat)) {
        return false;
    }

    //directorio raíz
    uint32_t total_entradas = cantidad_entradas_directorio();
    t_entrada_directorio entrada_vacia = {0};

    for (uint32_t i = 0; i < total_entradas; i++) {
        if (!serializar_entrada_directorio(archivo_filesystem, &entrada_vacia)) {
            return false;
        }
    }

    //bloques de datos (inicializados en cero para completar el volumen)
    uint32_t bloques_datos = cant_bloques - bloques_reservados;
    if (!escribir_ceros(archivo_filesystem, bloques_datos * tam_bloque)) {
        return false;
    }

    fflush(archivo_filesystem);
    return true;
}

bool inicializar_journal(void) {
    if (!abrir_archivo_journal()) {
        return false;
    }

    t_list *asientos = leer_asientos_journal();
    if (asientos == NULL) {
        return false;
    }

    for (int i = 0; i < list_size(asientos); i++) {
        t_asiento_journal *asiento = list_get(asientos, i);

        if (asiento->tiene_commit && !asiento->tiene_applied) {
            aplicar_asiento_en_filesystem(asiento);
            marcar_asiento_applied(asiento);
            log_info(logger, "## Recuperación - Asiento: %u - APLICADO", asiento->id);
        } else {
            log_info(logger, "## Recuperación - Asiento: %u - DESCARTADO", asiento->id);
        }
    }

    list_destroy_and_destroy_elements(asientos, (void (*)(void *)) destruir_asiento_journal);
    return true;
}

static bool asegurar_directorio_storage(char *ruta) {
    DIR *directorio = opendir(ruta);
    if (directorio != NULL) {
        closedir(directorio);
        return true;
    }

    return mkdir(ruta, 0777) == 0;
}

static bool escribir_ceros(FILE *archivo, uint32_t cantidad) {
    uint8_t cero = 0;
    for (uint32_t i = 0; i < cantidad; i++) {
        if (fwrite(&cero, sizeof(uint8_t), 1, archivo) != 1) {
            return false;
        }
    }
    return true;
}

bool serializar_superbloque(FILE *archivo, t_superbloque *superbloque) {
    if (fwrite(superbloque->firma, sizeof(char), TAM_FIRMA_FILESYSTEM, archivo) != TAM_FIRMA_FILESYSTEM) {
        return false;
    }
    if (fwrite(&superbloque->tam_bloque, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fwrite(&superbloque->cant_bloques, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fwrite(&superbloque->bloques_directorio, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    return true;
}

bool deserializar_superbloque(FILE *archivo, t_superbloque *superbloque) {
    if (fread(superbloque->firma, sizeof(char), TAM_FIRMA_FILESYSTEM, archivo) != TAM_FIRMA_FILESYSTEM) {
        return false;
    }
    superbloque->firma[TAM_FIRMA_FILESYSTEM] = '\0';

    if (fread(&superbloque->tam_bloque, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fread(&superbloque->cant_bloques, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fread(&superbloque->bloques_directorio, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    return true;
}

bool serializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada) {
    if (fwrite(&entrada->estado, sizeof(uint8_t), 1, archivo) != 1) {
        return false;
    }
    if (fwrite(entrada->nombre, sizeof(char), TAM_NOMBRE_CHECKPOINT, archivo) != TAM_NOMBRE_CHECKPOINT) {
        return false;
    }
    if (fwrite(&entrada->tam_checkpoint, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fwrite(&entrada->primer_bloque_datos, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    return true;
}

bool deserializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada) {
    if (fread(&entrada->estado, sizeof(uint8_t), 1, archivo) != 1) {
        return false;
    }
    if (fread(entrada->nombre, sizeof(char), TAM_NOMBRE_CHECKPOINT, archivo) != TAM_NOMBRE_CHECKPOINT) {
        return false;
    }
    if (fread(&entrada->tam_checkpoint, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    if (fread(&entrada->primer_bloque_datos, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }
    return true;
}

bool leer_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t *valor) {
    if (nro_entrada >= (uint32_t) configuracion.cant_bloques) {
        return false;
    }

    long offset = (long) configuracion.tam_bloque + (long) nro_entrada * sizeof(uint32_t);

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0 || fread(valor, sizeof(uint32_t), 1, archivo) != 1) {
        return false;
    }

    *valor &= MASCARA_FAT;

    log_info(logger, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", nro_entrada, *valor);
    return true;
}

void escribir_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t valor) {
    long offset = (long) configuracion.tam_bloque + (long) nro_entrada * sizeof(uint32_t);

    valor &= MASCARA_FAT;

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return;
    }

    if (fwrite(&valor, sizeof(uint32_t), 1, archivo) != 1) {
        return;
    }

    log_info(logger, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", nro_entrada, valor);
}

uint32_t buscar_bloque_libre_fat(FILE *archivo) {
    uint32_t valor;
    for (uint32_t entrada = 0; entrada < (uint32_t) configuracion.cant_bloques; entrada++) {
        if (!leer_entrada_fat(archivo, entrada, &valor)) {
            return UINT32_MAX;
        }
        if (valor == VALOR_BLOQUE_LIBRE) {
            return entrada;
        }
    }
    return UINT32_MAX;
}

uint32_t cantidad_entradas_directorio(void) {
    return ((uint32_t) configuracion.bloques_directorio * (uint32_t) configuracion.tam_bloque) / TAM_ENTRADA_DIRECTORIO;
}

static uint32_t calcular_bloques_fat(void) {
    uint32_t bytes_fat = (uint32_t) configuracion.cant_bloques * sizeof(uint32_t);
    uint32_t bloques = bytes_fat / configuracion.tam_bloque;
    if (bytes_fat % configuracion.tam_bloque != 0) {
        bloques++;
    }
    return bloques;
}

static bool es_bloque_de_datos(uint32_t nro_bloque) {
    uint32_t bloques_fat = calcular_bloques_fat();
    uint32_t primer_bloque_datos = 1 + bloques_fat + configuracion.bloques_directorio;
    return nro_bloque >= primer_bloque_datos && nro_bloque < (uint32_t) configuracion.cant_bloques;
}

bool leer_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer) {
    if (!es_bloque_de_datos(nro_bloque)) {
        return false;
    }

    long offset = (long) nro_bloque * (long) configuracion.tam_bloque;

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return fread(buffer, configuracion.tam_bloque, 1, archivo) == 1;
}

bool escribir_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer) {
    if (!es_bloque_de_datos(nro_bloque)) {
        return false;
    }

    long offset = (long) nro_bloque * (long) configuracion.tam_bloque;

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return fwrite(buffer, configuracion.tam_bloque, 1, archivo) == 1;
}

bool leer_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada) {
    if (indice >= cantidad_entradas_directorio()) {
        return false;
    }

    uint32_t bloques_fat = calcular_bloques_fat();
    long offset = (long) (1 + bloques_fat) * (long) configuracion.tam_bloque + (long) indice * TAM_ENTRADA_DIRECTORIO;

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return deserializar_entrada_directorio(archivo, entrada);
}

bool escribir_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada) {
    if (indice >= cantidad_entradas_directorio()) {
        return false;
    }

    uint32_t bloques_fat = calcular_bloques_fat();
    long offset = (long) (1 + bloques_fat) * (long) configuracion.tam_bloque + (long) indice * TAM_ENTRADA_DIRECTORIO;

    usleep(configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return serializar_entrada_directorio(archivo, entrada);
}

static bool aplicar_asiento_en_filesystem(t_asiento_journal *asiento) {
    for (int i = 0; i < list_size(asiento->modificaciones); i++) {
        t_modificacion_journal *mod = list_get(asiento->modificaciones, i);

        if (mod->tipo == MOD_DIR) {
            t_entrada_directorio entrada = {0};
            entrada.estado = mod->estado_dir;
            if (mod->estado_dir == 1) {
                strncpy(entrada.nombre, mod->nombre_checkpoint, TAM_NOMBRE_CHECKPOINT - 1);
                entrada.tam_checkpoint = mod->tam_checkpoint;
                entrada.primer_bloque_datos = mod->bloque_inicial;
            }
            if (!escribir_entrada_directorio(archivo_filesystem, mod->indice_dir, &entrada)) {
                return false;
            }
        } else if (mod->tipo == MOD_FAT) {
            escribir_entrada_fat(archivo_filesystem, mod->entrada_fat, mod->valor_fat);
        } else if (mod->tipo == MOD_WRITE) {
            if (!escribir_bloque_datos(archivo_filesystem, mod->nro_bloque, mod->contenido_bloque)) {
                return false;
            }
            log_info(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %u",
                     asiento->nombre_checkpoint, mod->nro_bloque);
        }
    }

    fflush(archivo_filesystem);
    return true;
}

static bool buscar_checkpoint_fs(const char *nombre, uint32_t *indice, t_entrada_directorio *entrada) {
    for (uint32_t i = 0; i < cantidad_entradas_directorio(); i++) {
        t_entrada_directorio actual;
        if (!leer_entrada_directorio(archivo_filesystem, i, &actual)) {
            return false;
        }
        if (actual.estado == 1 && strcmp(actual.nombre, nombre) == 0) {
            *indice = i;
            *entrada = actual;
            return true;
        }
    }
    return false;
}

static bool buscar_entrada_libre_fs(uint32_t *indice) {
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

static bool obtener_cadena_fat(uint32_t primer_bloque, uint32_t **cadena_salida, uint32_t *cantidad_salida) {
    *cadena_salida = NULL;
    *cantidad_salida = 0;

    if (!es_bloque_de_datos(primer_bloque)) {
        return true;
    }

    uint32_t capacidad = 16;
    uint32_t *cadena = malloc(capacidad * sizeof(uint32_t));
    uint32_t cantidad = 0;
    uint32_t actual = primer_bloque;

    while (actual < (uint32_t) configuracion.cant_bloques && cantidad < (uint32_t) configuracion.cant_bloques) {
        if (cantidad == capacidad) {
            capacidad *= 2;
            cadena = realloc(cadena, capacidad * sizeof(uint32_t));
        }
        cadena[cantidad++] = actual;

        uint32_t siguiente;
        if (!leer_entrada_fat(archivo_filesystem, actual, &siguiente)) {
            free(cadena);
            return false;
        }

        if (siguiente == VALOR_FIN_CHECKPOINT) {
            *cadena_salida = cadena;
            *cantidad_salida = cantidad;
            return true;
        }

        if (siguiente == VALOR_BLOQUE_LIBRE || siguiente == VALOR_BLOQUE_RESERVADO) {
            break;
        }

        actual = siguiente;
    }

    *cadena_salida = cadena;
    *cantidad_salida = cantidad;
    return true;
}

static bool bloque_en_lista(uint32_t *lista, uint32_t cantidad, uint32_t bloque) {
    for (uint32_t i = 0; i < cantidad; i++) {
        if (lista[i] == bloque) {
            return true;
        }
    }
    return false;
}

resultado_operacion storage_guardar_checkpoint(const char *nombre, const void *datos, uint32_t tamanio) {
    pthread_mutex_lock(&mutex_filesystem);

    log_info(logger, "## Solicitud Guardar Checkpoint: %s", nombre);

    if (nombre == NULL || strlen(nombre) == 0 || strlen(nombre) >= TAM_NOMBRE_CHECKPOINT) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    uint32_t indice_directorio = 0;
    t_entrada_directorio entrada_anterior = {0};
    bool existe = buscar_checkpoint_fs(nombre, &indice_directorio, &entrada_anterior);

    if (!existe && !buscar_entrada_libre_fs(&indice_directorio)) {
        log_info(logger, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_SIN_ESPACIO;
    }

    uint32_t *bloques_anteriores = NULL;
    uint32_t cant_anteriores = 0;
    if (existe) {
        if (!obtener_cadena_fat(entrada_anterior.primer_bloque_datos, &bloques_anteriores, &cant_anteriores)) {
            pthread_mutex_unlock(&mutex_filesystem);
            return RESULTADO_ERROR;
        }
    }

    uint32_t tam_bloque = (uint32_t) configuracion.tam_bloque;
    uint32_t bloques_necesarios = (tamanio == 0) ? 1 : (tamanio + tam_bloque - 1) / tam_bloque;
    uint32_t *bloques_nuevos = malloc(bloques_necesarios * sizeof(uint32_t));
    uint32_t asignados = 0;

    for (uint32_t entrada = 0; entrada < (uint32_t) configuracion.cant_bloques && asignados < bloques_necesarios; entrada++) {
        uint32_t valor_fat = 0;
        if (!leer_entrada_fat(archivo_filesystem, entrada, &valor_fat)) {
            free(bloques_nuevos);
            free(bloques_anteriores);
            pthread_mutex_unlock(&mutex_filesystem);
            return RESULTADO_ERROR;
        }

        if (valor_fat == VALOR_BLOQUE_LIBRE || bloque_en_lista(bloques_anteriores, cant_anteriores, entrada)) {
            bloques_nuevos[asignados++] = entrada;
        }
    }

    if (asignados < bloques_necesarios) {
        log_info(logger, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
        free(bloques_nuevos);
        free(bloques_anteriores);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_SIN_ESPACIO;
    }

    t_asiento_journal *asiento = crear_asiento_journal(nombre);

    agregar_mod_dir(asiento, indice_directorio, 1, nombre, tamanio, bloques_nuevos[0]);

    for (uint32_t i = 0; i < cant_anteriores; i++) {
        if (!bloque_en_lista(bloques_nuevos, bloques_necesarios, bloques_anteriores[i])) {
            agregar_mod_fat(asiento, bloques_anteriores[i], VALOR_BLOQUE_LIBRE);
        }
    }

    for (uint32_t i = 0; i < bloques_necesarios; i++) {
        uint32_t valor_siguiente = (i + 1 < bloques_necesarios) ? bloques_nuevos[i + 1] : VALOR_FIN_CHECKPOINT;
        agregar_mod_fat(asiento, bloques_nuevos[i], valor_siguiente);
    }

    const uint8_t *bytes_datos = (const uint8_t *) datos;
    uint8_t *buffer_bloque = malloc(tam_bloque);

    for (uint32_t i = 0; i < bloques_necesarios; i++) {
        memset(buffer_bloque, 0, tam_bloque);
        uint32_t offset_datos = i * tam_bloque;
        if (offset_datos < tamanio) {
            uint32_t bytes_a_copiar = tamanio - offset_datos;
            if (bytes_a_copiar > tam_bloque) {
                bytes_a_copiar = tam_bloque;
            }
            memcpy(buffer_bloque, bytes_datos + offset_datos, bytes_a_copiar);
        }
        agregar_mod_write(asiento, bloques_nuevos[i], buffer_bloque);
    }

    free(buffer_bloque);
    free(bloques_nuevos);
    free(bloques_anteriores);

    if (!registrar_y_commitear_asiento(asiento)) {
        destruir_asiento_journal(asiento);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    if (!aplicar_asiento_en_filesystem(asiento) || !marcar_asiento_applied(asiento)) {
        destruir_asiento_journal(asiento);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    destruir_asiento_journal(asiento);
    log_info(logger, "## Guardado Checkpoint: %s - Tamaño: %u completada", nombre, tamanio);

    pthread_mutex_unlock(&mutex_filesystem);
    return RESULTADO_OK;
}

resultado_operacion storage_cargar_checkpoint(const char *nombre, void **datos, uint32_t *tamanio) {
    pthread_mutex_lock(&mutex_filesystem);

    log_info(logger, "## Solicitud Cargar Checkpoint: %s", nombre);

    *datos = NULL;
    *tamanio = 0;

    if (nombre == NULL) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t indice_directorio = 0;
    t_entrada_directorio entrada = {0};
    if (!buscar_checkpoint_fs(nombre, &indice_directorio, &entrada)) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t tam_total = entrada.tam_checkpoint;
    uint8_t *buffer_salida = malloc(tam_total > 0 ? tam_total : 1);
    uint8_t *buffer_bloque = malloc(configuracion.tam_bloque);

    uint32_t bloque_actual = entrada.primer_bloque_datos;
    uint32_t bytes_restantes = tam_total;
    uint32_t offset_copia = 0;

    while (bytes_restantes > 0) {
        if (!leer_bloque_datos(archivo_filesystem, bloque_actual, buffer_bloque)) {
            free(buffer_bloque);
            free(buffer_salida);
            pthread_mutex_unlock(&mutex_filesystem);
            return RESULTADO_ERROR;
        }

        log_info(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", entrada.nombre, bloque_actual);

        uint32_t bytes_del_bloque = bytes_restantes;
        if (bytes_del_bloque > (uint32_t) configuracion.tam_bloque) {
            bytes_del_bloque = (uint32_t) configuracion.tam_bloque;
        }

        memcpy(buffer_salida + offset_copia, buffer_bloque, bytes_del_bloque);
        offset_copia += bytes_del_bloque;
        bytes_restantes -= bytes_del_bloque;

        if (bytes_restantes == 0) {
            break;
        }

        uint32_t siguiente = 0;
        if (!leer_entrada_fat(archivo_filesystem, bloque_actual, &siguiente)) {
            free(buffer_bloque);
            free(buffer_salida);
            pthread_mutex_unlock(&mutex_filesystem);
            return RESULTADO_ERROR;
        }

        if (siguiente == VALOR_FIN_CHECKPOINT || siguiente == VALOR_BLOQUE_LIBRE || siguiente == VALOR_BLOQUE_RESERVADO) {
            break;
        }

        bloque_actual = siguiente;
    }

    free(buffer_bloque);

    *datos = buffer_salida;
    *tamanio = tam_total;

    log_info(logger, "## Carga Checkpoint: %s - Tamaño: %u completada", nombre, tam_total);

    pthread_mutex_unlock(&mutex_filesystem);
    return RESULTADO_OK;
}

resultado_operacion storage_eliminar_checkpoint(const char *nombre) {
    pthread_mutex_lock(&mutex_filesystem);

    log_info(logger, "## Solicitud Eliminacion Checkpoint: %s", nombre);

    if (nombre == NULL) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t indice_directorio = 0;
    t_entrada_directorio entrada = {0};
    if (!buscar_checkpoint_fs(nombre, &indice_directorio, &entrada)) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t *bloques_cadena = NULL;
    uint32_t cant_bloques_cadena = 0;
    if (!obtener_cadena_fat(entrada.primer_bloque_datos, &bloques_cadena, &cant_bloques_cadena)) {
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    t_asiento_journal *asiento = crear_asiento_journal(nombre);

    agregar_mod_dir(asiento, indice_directorio, 0, "", 0, 0);

    for (uint32_t i = 0; i < cant_bloques_cadena; i++) {
        agregar_mod_fat(asiento, bloques_cadena[i], VALOR_BLOQUE_LIBRE);
    }

    free(bloques_cadena);

    if (!registrar_y_commitear_asiento(asiento)) {
        destruir_asiento_journal(asiento);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    if (!aplicar_asiento_en_filesystem(asiento) || !marcar_asiento_applied(asiento)) {
        destruir_asiento_journal(asiento);
        pthread_mutex_unlock(&mutex_filesystem);
        return RESULTADO_ERROR;
    }

    destruir_asiento_journal(asiento);
    log_info(logger, "## Eliminacion Checkpoint: %s - Tamaño: %u completada", nombre, entrada.tam_checkpoint);

    pthread_mutex_unlock(&mutex_filesystem);
    return RESULTADO_OK;
}