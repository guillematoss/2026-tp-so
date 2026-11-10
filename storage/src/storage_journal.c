#include "storage_journal.h"

static uint32_t proximo_id_asiento = 1;

static void liberar_modificacion(void *elemento);
static void bytes_a_hex(const uint8_t *bytes, uint32_t cantidad, char *salida_hex);
static bool hex_a_bytes(const char *texto_hex, uint8_t *salida_bytes, uint32_t cantidad_bytes);
static bool escribir_linea_journal(const char *linea);

bool abrir_archivo_journal(void) {
    char ruta_journal[1024];
    snprintf(ruta_journal, sizeof(ruta_journal), "%s/journal.log", configuracion.path_storage);

    archivo_journal = fopen(ruta_journal, "a+");
    return archivo_journal != NULL;
}

t_asiento_journal *crear_asiento_journal(const char *nombre_checkpoint) {
    t_asiento_journal *asiento = calloc(1, sizeof(t_asiento_journal));
    asiento->id = proximo_id_asiento++;
    strcpy(asiento->nombre_checkpoint, nombre_checkpoint);
    asiento->modificaciones = list_create();
    return asiento;
}

static void liberar_modificacion(void *elemento) {
    t_modificacion_journal *mod = (t_modificacion_journal *) elemento;
    free(mod->contenido_bloque);
    free(mod);
}

void destruir_asiento_journal(void *elemento) {
    t_asiento_journal *asiento = (t_asiento_journal *) elemento;
    list_destroy_and_destroy_elements(asiento->modificaciones, liberar_modificacion);
    free(asiento);
}

void agregar_mod_dir(t_asiento_journal *asiento, uint32_t indice, uint8_t estado, const char *nombre, uint32_t tam, uint32_t bloque_ini) {
    t_modificacion_journal *mod = calloc(1, sizeof(t_modificacion_journal));
    mod->tipo = MOD_DIR;
    mod->indice_dir = indice;
    mod->estado_dir = estado;
    strcpy(mod->nombre_checkpoint, nombre);
    mod->tam_checkpoint = tam;
    mod->bloque_inicial = bloque_ini;
    list_add(asiento->modificaciones, mod);
}

void agregar_mod_fat(t_asiento_journal *asiento, uint32_t entrada, uint32_t valor) {
    t_modificacion_journal *mod = calloc(1, sizeof(t_modificacion_journal));
    mod->tipo = MOD_FAT;
    mod->entrada_fat = entrada;
    mod->valor_fat = valor;
    list_add(asiento->modificaciones, mod);
}

void agregar_mod_write(t_asiento_journal *asiento, uint32_t bloque, const void *contenido) {
    t_modificacion_journal *mod = calloc(1, sizeof(t_modificacion_journal));
    mod->tipo = MOD_WRITE;
    mod->nro_bloque = bloque;
    mod->contenido_bloque = malloc(configuracion.tam_bloque);
    memcpy(mod->contenido_bloque, contenido, configuracion.tam_bloque);
    list_add(asiento->modificaciones, mod);
}

static void bytes_a_hex(const uint8_t *bytes, uint32_t cantidad, char *salida_hex) {
    for (uint32_t i = 0; i < cantidad; i++) {
        sprintf(salida_hex + (i * 2), "%02X", bytes[i]);
    }
    salida_hex[cantidad * 2] = '\0';
}

int valor_hexadecimal(char caracter) {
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

static bool hex_a_bytes(const char *texto_hex, uint8_t *salida_bytes, uint32_t cantidad_bytes) {
    for (uint32_t i = 0; i < cantidad_bytes; i++) {
        int alto = valor_hexadecimal(texto_hex[i * 2]);
        int bajo = valor_hexadecimal(texto_hex[i * 2 + 1]);
        if (alto < 0 || bajo < 0) {
            return false;
        }
        salida_bytes[i] = (uint8_t) ((alto << 4) | bajo);
    }
    return true;
}

static bool escribir_linea_journal(const char *linea) {
    size_t longitud = strlen(linea);
    if (fwrite(linea, sizeof(char), longitud, archivo_journal) != longitud) {
        return false;
    }
    if (fwrite("\n", sizeof(char), 1, archivo_journal) != 1) {
        return false;
    }
    if (fflush(archivo_journal) != 0) {
        return false;
    }
    if (fsync(fileno(archivo_journal)) != 0) {
        return false;
    }
    return true;
}

bool registrar_y_commitear_asiento(t_asiento_journal *asiento) {
    char linea_inicio[128];
    snprintf(linea_inicio, sizeof(linea_inicio), "RECORD_STARTED: %u", asiento->id);
    if (!escribir_linea_journal(linea_inicio)) {
        return false;
    }
    log_info(logger, "## Asiento iniciado: %u", asiento->id);

    int max_linea = configuracion.tam_bloque * 2 + 256;
    char *linea_mod = malloc(max_linea);
    char *hex_bloque = malloc(configuracion.tam_bloque * 2 + 1);

    for (int i = 0; i < list_size(asiento->modificaciones); i++) {
        t_modificacion_journal *mod = list_get(asiento->modificaciones, i);

        if (mod->tipo == MOD_DIR) {
            snprintf(linea_mod, max_linea,
                     "OP_DIR: Directorio %u - Checkpoint \"%s\" - Tamaño %u - Bloque Inicial 0x%08X",
                     mod->indice_dir, mod->nombre_checkpoint, mod->tam_checkpoint, mod->bloque_inicial);
        } else if (mod->tipo == MOD_FAT) {
            snprintf(linea_mod, max_linea,
                     "OP_FAT: Entrada 0x%08X -> Valor 0x%08X",
                     mod->entrada_fat, mod->valor_fat);
        } else if (mod->tipo == MOD_WRITE) {
            bytes_a_hex(mod->contenido_bloque, configuracion.tam_bloque, hex_bloque);
            snprintf(linea_mod, max_linea,
                     "OP_WRITE: Bloque 0x%08X - Contenido: %s",
                     mod->nro_bloque, hex_bloque);
        }

        if (!escribir_linea_journal(linea_mod)) {
            free(hex_bloque);
            free(linea_mod);
            return false;
        }

        log_info(logger, "## Asiento: %u - Modificacion: %s", asiento->id, linea_mod);
    }

    free(hex_bloque);
    free(linea_mod);

    usleep(configuracion.retardo_commit * 1000);

    char linea_commit[128];
    snprintf(linea_commit, sizeof(linea_commit), "RECORD_COMMITED %u", asiento->id);
    if (!escribir_linea_journal(linea_commit)) {
        return false;
    }
    log_info(logger, "## Nueva marca en asiento: %u: - COMMIT", asiento->id);

    return true;
}

bool marcar_asiento_applied(t_asiento_journal *asiento) {
    char linea_applied[128];
    snprintf(linea_applied, sizeof(linea_applied), "RECORD_APPLIED %u", asiento->id);
    if (!escribir_linea_journal(linea_applied)) {
        return false;
    }
    log_info(logger, "## Nueva marca en asiento: %u: - APPLIED", asiento->id);
    return true;
}

t_list *leer_asientos_journal(void) {
    if (fseek(archivo_journal, 0, SEEK_SET) != 0) {
        return NULL;
    }

    t_list *asientos = list_create();
    t_asiento_journal *actual = NULL;

    int max_linea = configuracion.tam_bloque * 2 + 512;
    char *linea = malloc(max_linea);
    char *hex_bloque = malloc(configuracion.tam_bloque * 2 + 1);

    while (fgets(linea, max_linea, archivo_journal) != NULL) {
        linea[strcspn(linea, "\r\n")] = '\0';

        if (linea[0] == '\0') {
            continue;
        }

        uint32_t id_leido = 0;
        if (sscanf(linea, "RECORD_STARTED: %u", &id_leido) == 1) {
            actual = crear_asiento_journal("");
            actual->id = id_leido;
            if (id_leido >= proximo_id_asiento) {
                proximo_id_asiento = id_leido + 1;
            }
            list_add(asientos, actual);
            continue;
        }

        if (actual == NULL) {
            continue;
        }

        uint32_t indice_dir = 0, tam = 0, bloque_ini = 0, entrada = 0, valor = 0, bloque = 0;
        char nombre[TAM_NOMBRE_CHECKPOINT] = {0};

        if (sscanf(linea, "OP_DIR: Directorio %u - Checkpoint \"%22[^\"]\" - Tamaño %u - Bloque Inicial 0x%x",
                   &indice_dir, nombre, &tam, &bloque_ini) == 4) {
            strcpy(actual->nombre_checkpoint, nombre);
            agregar_mod_dir(actual, indice_dir, 1, nombre, tam, bloque_ini);
        } else if (sscanf(linea, "OP_DIR: Directorio %u - Checkpoint \"\" - Tamaño %u - Bloque Inicial 0x%x",
                          &indice_dir, &tam, &bloque_ini) == 3) {
            agregar_mod_dir(actual, indice_dir, 0, "", 0, 0);
        } else if (sscanf(linea, "OP_FAT: Entrada 0x%x -> Valor 0x%x", &entrada, &valor) == 2) {
            agregar_mod_fat(actual, entrada, valor);
        } else if (sscanf(linea, "OP_WRITE: Bloque 0x%x - Contenido: %s", &bloque, hex_bloque) == 2) {
            uint8_t *bytes_bloque = calloc(1, configuracion.tam_bloque);
            if (hex_a_bytes(hex_bloque, bytes_bloque, configuracion.tam_bloque)) {
                agregar_mod_write(actual, bloque, bytes_bloque);
            }
            free(bytes_bloque);
        } else if (sscanf(linea, "RECORD_COMMITED %u", &id_leido) == 1 && id_leido == actual->id) {
            actual->tiene_commit = true;
        } else if (sscanf(linea, "RECORD_APPLIED %u", &id_leido) == 1 && id_leido == actual->id) {
            actual->tiene_applied = true;
        }
    }

    free(hex_bloque);
    free(linea);
    fseek(archivo_journal, 0, SEEK_END);
    return asientos;
}