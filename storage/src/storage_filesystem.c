#include "storage_filesystem.h"

#define VALOR_BLOQUE_RESERVADO 0x0FFFFFFE
#define MASCARA_FAT 0x0FFFFFFF
#define BLOQUE_SUPERBLOQUE 0

static bool asegurar_directorio_storage(const char *ruta);
static bool escribir_ceros(FILE *archivo, uint32_t cantidad);
static bool escribir_valor_fat(FILE *archivo, uint32_t valor);
static bool es_bloque_de_datos(uint32_t nro_bloque);

bool inicializar_filesystem(void) {
    if (!asegurar_directorio_storage(configuracion.path_storage)) {
        return false;
    }

    if (configuracion.path_storage == NULL || configuracion.tam_bloque <= 0 || configuracion.cant_bloques <= 0 ||
         configuracion.bloques_directorio < 0 || configuracion.bloques_directorio >= configuracion.cant_bloques) {
        return false;
    }

    const char *separador = "";
    size_t longitud = strlen(configuracion.path_storage);

    if (longitud > 0 && configuracion.path_storage[longitud - 1] != '/') {
        separador = "/";
    }

    char ruta_filesystem[1024];

    snprintf(ruta_filesystem, sizeof(ruta_filesystem), "%s%sfilesystem.bin", configuracion.path_storage, separador);

    archivo_filesystem = fopen(ruta_filesystem, "rb+");

    if (archivo_filesystem != NULL) {
        return true;
    }

    archivo_filesystem = fopen(ruta_filesystem, "wb+");

    if (archivo_filesystem == NULL) {
        return false;
    }

    FILE *archivo = archivo_filesystem;

    uint32_t tam_bloque = (uint32_t) configuracion.tam_bloque;
    uint32_t cant_bloques = (uint32_t) configuracion.cant_bloques;
    uint32_t bloques_directorio = (uint32_t) configuracion.bloques_directorio;

    uint32_t entradas_fat = cant_bloques;
    uint32_t bytes_fat = entradas_fat * sizeof(uint32_t);

    uint32_t bloques_fat = (bytes_fat + tam_bloque - 1) / tam_bloque;

    uint32_t bytes_superbloque = TAM_FIRMA_FILESYSTEM + (3 * sizeof(uint32_t));

    t_superbloque superbloque = {
        .firma = FIRMA_FILESYSTEM,
        .tam_bloque = tam_bloque,
        .cant_bloques = cant_bloques,
        .bloques_directorio = bloques_directorio
    };

    if (!serializar_superbloque(archivo, &superbloque)) {
        fclose(archivo);
        return false;
    }

    if (bytes_superbloque > tam_bloque) {
        fclose(archivo);
        return false;
    }

    if (!escribir_ceros(archivo, tam_bloque - bytes_superbloque)) {
        fclose(archivo);
        return false;
    }

    uint32_t bloques_reservados = 1 + bloques_fat + bloques_directorio;

    if (bloques_reservados >= cant_bloques) {
        fclose(archivo);
        return false;
    }

    uint32_t primer_bloque_directorio = bloques_reservados;
    uint32_t ultimo_bloque_directorio = primer_bloque_directorio + bloques_directorio;

    for (uint32_t bloque = 0; bloque < cant_bloques; bloque++) {
        uint32_t valor_fat = 0;

        bool es_superbloque = bloque == 0;
        bool es_fat = bloque >= 1 && bloque < bloques_reservados;
        bool es_directorio = bloque >= primer_bloque_directorio && bloque < ultimo_bloque_directorio;

        if (es_superbloque || es_fat || es_directorio) {
            valor_fat = VALOR_BLOQUE_RESERVADO;
        }

        if (!escribir_valor_fat(archivo, valor_fat)) {
            fclose(archivo);
            return false;
        }
    }

    uint32_t bytes_escritos_fat = cant_bloques * sizeof(uint32_t);
    uint32_t bytes_totales_fat = bloques_fat * tam_bloque;

    if (!escribir_ceros(archivo, bytes_totales_fat - bytes_escritos_fat)) {
        fclose(archivo);
        return false;
    }

    uint32_t cantidad_entradas_directorio = (bloques_directorio * tam_bloque) / 32;

    t_entrada_directorio entrada = {
        .estado = 0,
        .nombre = {0},
        .tam_checkpoint = 0,
        .primer_bloque_datos = 0
    };

    for (uint32_t i = 0; i < cantidad_entradas_directorio; i++) {
        if (!serializar_entrada_directorio(archivo, &entrada)) {
            fclose(archivo);
            return false;
        }
    }

    if (fflush(archivo) != 0) {
        fclose(archivo);
        return false;
    }

    return true;
}

static bool asegurar_directorio_storage(const char *ruta) {
    DIR *directorio = opendir(ruta);

    if (directorio != NULL) {
        closedir(directorio);
        return true;
    }

    if (mkdir(ruta, 0777) == 0) {
        return true;
    }

    directorio = opendir(ruta);

    if (directorio == NULL) {
        return false;
    }

    closedir(directorio);
    return true;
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

static bool escribir_valor_fat(FILE *archivo, uint32_t valor) {
    return fwrite(&valor, sizeof(uint32_t), 1, archivo) == 1;
}

bool serializar_superbloque(FILE *archivo, const t_superbloque *superbloque) {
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

bool serializar_entrada_directorio(FILE *archivo, const t_entrada_directorio *entrada) {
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

bool deserializar_superbloque(FILE *archivo, t_superbloque *superbloque) {
    if (fread(superbloque->firma, sizeof(char), TAM_FIRMA_FILESYSTEM, archivo) != TAM_FIRMA_FILESYSTEM) {
        return false;
    }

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

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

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

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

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

        if (valor == 0) {
            return entrada;
        }
    }

    return UINT32_MAX;
}

uint32_t cantidad_entradas_directorio(void) {
    return ((uint32_t) configuracion.bloques_directorio * (uint32_t) configuracion.tam_bloque) / sizeof(t_entrada_directorio);
}

static uint32_t calcular_bloques_fat(void) {
    uint32_t bytes_fat = (uint32_t) configuracion.cant_bloques * sizeof(uint32_t);
    return (bytes_fat + configuracion.tam_bloque - 1) / configuracion.tam_bloque;
}

bool leer_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer) {
    if (!es_bloque_de_datos(nro_bloque) || buffer == NULL) {
        return false;
    }
    
    long offset = (long) nro_bloque * (long) configuracion.tam_bloque;

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return fread(buffer, configuracion.tam_bloque, 1, archivo) == 1;
}

bool escribir_bloque_datos(FILE *archivo, uint32_t nro_bloque, const void *buffer) {
    if (!es_bloque_de_datos(nro_bloque) || buffer == NULL) {
        return false;
    }

    long offset = (long) nro_bloque * (long) configuracion.tam_bloque;

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return fwrite(buffer, configuracion.tam_bloque, 1, archivo) == 1;
}

static bool es_bloque_de_datos(uint32_t nro_bloque) {
    uint32_t bloques_fat = ((uint32_t) configuracion.cant_bloques * sizeof(uint32_t) + configuracion.tam_bloque - 1) / configuracion.tam_bloque;

    uint32_t primer_bloque_datos = 1 + bloques_fat + configuracion.bloques_directorio;

    return nro_bloque >= primer_bloque_datos && nro_bloque < (uint32_t) configuracion.cant_bloques;
}

bool leer_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada) {
    uint32_t bloques_fat = calcular_bloques_fat();

    if (archivo == NULL || entrada == NULL || indice >= cantidad_entradas_directorio()) {
        return false;
    }

    long offset = (long) (1 + bloques_fat) * (long) configuracion.tam_bloque + (long) indice * sizeof(t_entrada_directorio);

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return deserializar_entrada_directorio(archivo, entrada);
}

bool escribir_entrada_directorio(FILE *archivo, uint32_t indice, const t_entrada_directorio *entrada) {
    uint32_t bloques_fat = calcular_bloques_fat();

    if (archivo == NULL || entrada == NULL || indice >= cantidad_entradas_directorio()) {
        return false;
    }

    long offset = (long) (1 + bloques_fat) * (long) configuracion.tam_bloque + (long) indice * sizeof(t_entrada_directorio);

    usleep((useconds_t) configuracion.retardo_acceso_bloque * 1000);

    if (fseek(archivo, offset, SEEK_SET) != 0) {
        return false;
    }

    return serializar_entrada_directorio(archivo, entrada);
}