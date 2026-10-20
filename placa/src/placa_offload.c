#include "placa_offload.h"

static FILE *archivo_offload;
static uint32_t cant_slots_offload;
static uint32_t tam_pagina_offload;
static uint32_t retardo_offload_ms;
static bool *slots_ocupados;
static pthread_mutex_t mutex_offload; // protege slots_ocupados Y serializa el acceso al archivo

static void abrir_archivo_offload(const char *path, uint32_t tam_offload) {
    archivo_offload = fopen(path, "r+b");
    if (archivo_offload == NULL) {
        archivo_offload = fopen(path, "w+b");
        if (archivo_offload == NULL) {
            log_error(logger, "No se pudo crear el archivo de Offload en %s", path);
            exit(EXIT_FAILURE);
        }
    }

    // ftruncate ajusta el archivo exactamente al tamaño configurado,
    // sin importar si ya existía de una corrida anterior (lo extiende
    // con ceros si hace falta, o lo recorta si sobra).
    if (ftruncate(fileno(archivo_offload), tam_offload) != 0) {
        log_error(logger, "No se pudo establecer el tamaño del archivo de Offload");
        exit(EXIT_FAILURE);
    }
}

void offload_inicializar(void) {
    char *path = config_get_string_value(config, "PATH_OFFLOAD");
    uint32_t tam_offload = config_get_int_value(config, "TAM_OFFLOAD");
    tam_pagina_offload = config_get_int_value(config, "TAM_PAGINA");
    retardo_offload_ms = config_get_int_value(config, "RETARDO_OFFLOAD");

    abrir_archivo_offload(path, tam_offload);

    cant_slots_offload = tam_offload / tam_pagina_offload;
    slots_ocupados = malloc(sizeof(bool) * cant_slots_offload);
    for (uint32_t i = 0; i < cant_slots_offload; i++) slots_ocupados[i] = false;

    pthread_mutex_init(&mutex_offload, NULL);

    log_info(logger, "Offload inicializado: %u slots de %u bytes (%s)", cant_slots_offload, tam_pagina_offload, path);
}

void offload_destruir(void) {
    pthread_mutex_lock(&mutex_offload);
    fclose(archivo_offload);
    free(slots_ocupados);
    pthread_mutex_unlock(&mutex_offload);
    pthread_mutex_destroy(&mutex_offload);
}

bool offload_reservar_paginas(uint32_t jid, uint32_t cantidad_paginas, uint32_t *slots_resultado) {
    pthread_mutex_lock(&mutex_offload);

    uint32_t libres_encontrados = 0;
    for (uint32_t i = 0; i < cant_slots_offload && libres_encontrados < cantidad_paginas; i++) {
        if (!slots_ocupados[i]) libres_encontrados++;
    }

    if (libres_encontrados < cantidad_paginas) {
        pthread_mutex_unlock(&mutex_offload);
        log_warning(logger, "JID: %u - Sin espacio en Offload para %u páginas", jid, cantidad_paginas);
        return false;
    }

    uint32_t asignados = 0;
    for (uint32_t i = 0; i < cant_slots_offload && asignados < cantidad_paginas; i++) {
        if (!slots_ocupados[i]) {
            slots_ocupados[i] = true;
            slots_resultado[asignados] = i;
            asignados++;
        }
    }

    pthread_mutex_unlock(&mutex_offload);
    return true;
}

void offload_liberar_paginas(uint32_t jid, uint32_t *slots, uint32_t cantidad_paginas) {
    pthread_mutex_lock(&mutex_offload);
    for (uint32_t i = 0; i < cantidad_paginas; i++) {
        slots_ocupados[slots[i]] = false;
    }
    pthread_mutex_unlock(&mutex_offload);

    log_debug(logger, "JID: %u - Liberados %u slots de Offload", jid, cantidad_paginas);
}

void offload_leer_pagina(uint32_t slot, void *destino) {
    pthread_mutex_lock(&mutex_offload);

    fseek(archivo_offload, (long)slot * tam_pagina_offload, SEEK_SET);
    fread(destino, tam_pagina_offload, 1, archivo_offload);

    usleep(retardo_offload_ms * 1000);

    pthread_mutex_unlock(&mutex_offload);
}

void offload_escribir_pagina(uint32_t slot, const void *origen) {
    pthread_mutex_lock(&mutex_offload);

    fseek(archivo_offload, (long)slot * tam_pagina_offload, SEEK_SET);
    fwrite(origen, tam_pagina_offload, 1, archivo_offload);
    fflush(archivo_offload);

    usleep(retardo_offload_ms * 1000);

    pthread_mutex_unlock(&mutex_offload);
}



void offload_obtener_ocupacion(uint32_t *ocupados_out, uint32_t *totales_out) {
    pthread_mutex_lock(&mutex_offload);
    uint32_t ocupados = 0;
    for (uint32_t i = 0; i < cant_slots_offload; i++) {
        if (slots_ocupados[i]) ocupados++;
    }
    *ocupados_out = ocupados;
    *totales_out = cant_slots_offload;
    pthread_mutex_unlock(&mutex_offload);
}