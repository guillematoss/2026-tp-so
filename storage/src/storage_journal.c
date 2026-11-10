#include "storage_journal.h"

static uint32_t proximo_id_asiento = 1;

static t_asiento_journal *crear_asiento_journal_con_id(uint32_t id, const char *nombre_checkpoint);
static void liberar_modificacion(void *elemento);
static void bytes_a_hex(const uint8_t *bytes, uint32_t cantidad, char *salida_hex);
static int valor_hex(char c);
static bool hex_a_bytes(const char *texto_hex, uint8_t *salida_bytes, uint32_t cantidad_bytes);
static bool escribir_linea_journal(const char *linea);

bool abrir_archivo_journal(void) {
    char ruta_journal[1024];
    snprintf(ruta_journal, sizeof(ruta_journal), "%s/journal.log", configuracion.path_storage);

    archivo_journal = fopen(ruta_journal, "a+");
    return archivo_journal != NULL;
}

static t_asiento_journal *crear_asiento_journal_con_id(uint32_t id, const char *nombre_checkpoint) {
    t_asiento_journal *asiento = calloc(1, sizeof(t_asiento_journal));
    asiento->id = id;
    if (nombre_checkpoint != NULL) {
        strncpy(asiento->nombre_checkpoint, nombre_checkpoint, TAM_NOMBRE_CHECKPOINT - 1);
    }
    asiento->modificaciones = list_create();
    return asiento;
}

t_asiento_journal *crear_asiento_journal(const char *nombre_checkpoint) {
    return crear_asiento_journal_con_id(proximo_id_asiento++, nombre_checkpoint);
}

static void liberar_modificacion(void *elemento) {
    t_modificacion_journal *mod = (t_modificacion_journal *) elemento;
    if (mod->contenido_bloque != NULL) {
        free(mod->contenido_bloque);
    }
    free(mod);
}

void destruir_asiento_journal(t_asiento_journal *asiento) {
    if (asiento == NULL) {
        return;
    }
    list_destroy_and_destroy_elements(asiento->modificaciones, liberar_modificacion);
    free(asiento);
}

void agregar_mod_dir(t_asiento_journal *asiento, uint32_t indice, uint8_t estado, const char *nombre, uint32_t tam, uint32_t bloque_ini) {
    t_modificacion_journal *mod = calloc(1, sizeof(t_modificacion_journal));
    mod->tipo = MOD_DIR;
    mod->indice_dir = indice;
    mod->estado_dir = estado;
    if (nombre != NULL) {
        strncpy(mod->nombre_checkpoint, nombre, TAM_NOMBRE_CHECKPOINT - 1);
    }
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

static int valor_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool hex_a_bytes(const char *texto_hex, uint8_t *salida_bytes, uint32_t cantidad_bytes) {
    for (uint32_t i = 0; i < cantidad_bytes; i++) {
        int alto = valor_hex(texto_hex[i * 2]);
        int bajo = valor_hex(texto_hex[i * 2 + 1]);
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

    size_t max_linea = (size_t) configuracion.tam_bloque * 2 + 256;
    char *linea_mod = malloc(max_linea);
    char *hex_bloque = malloc((size_t) configuracion.tam_bloque * 2 + 1);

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
            bytes_a_hex(mod->contenido_bloque, (uint32_t) configuracion.tam_bloque, hex_bloque);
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

    size_t max_linea = (size_t) configuracion.tam_bloque * 2 + 512;
    char *linea = malloc(max_linea);

    while (fgets(linea, (int) max_linea, archivo_journal) != NULL) {
        size_t len = strlen(linea);
        while (len > 0 && (linea[len - 1] == '\n' || linea[len - 1] == '\r')) {
            linea[--len] = '\0';
        }

        if (len == 0) {
            continue;
        }

        uint32_t id_leido = 0;
        if (sscanf(linea, "RECORD_STARTED: %u", &id_leido) == 1) {
            actual = crear_asiento_journal_con_id(id_leido, "");
            list_add(asientos, actual);
            if (id_leido >= proximo_id_asiento) {
                proximo_id_asiento = id_leido + 1;
            }
            continue;
        }

        if (actual == NULL) {
            continue;
        }

        if (strncmp(linea, "OP_DIR:", 7) == 0) {
            uint32_t indice_dir = 0, tam = 0, bloque_ini = 0;
            if (sscanf(linea, "OP_DIR: Directorio %u", &indice_dir) == 1) {
                char *comilla1 = strchr(linea, '"');
                char *comilla2 = (comilla1 != NULL) ? strchr(comilla1 + 1, '"') : NULL;
                if (comilla1 != NULL && comilla2 != NULL) {
                    size_t largo_nombre = (size_t) (comilla2 - (comilla1 + 1));
                    char nombre[TAM_NOMBRE_CHECKPOINT] = {0};
                    if (largo_nombre >= TAM_NOMBRE_CHECKPOINT) {
                        largo_nombre = TAM_NOMBRE_CHECKPOINT - 1;
                    }
                    memcpy(nombre, comilla1 + 1, largo_nombre);
                    nombre[largo_nombre] = '\0';

                    if (sscanf(comilla2 + 1, " - Tamaño %u - Bloque Inicial 0x%x", &tam, &bloque_ini) == 2) {
                        uint8_t estado = (largo_nombre > 0) ? 1 : 0;
                        if (estado == 1) {
                            strncpy(actual->nombre_checkpoint, nombre, TAM_NOMBRE_CHECKPOINT - 1);
                        }
                        agregar_mod_dir(actual, indice_dir, estado, nombre, tam, bloque_ini);
                    }
                }
            }
        } else if (strncmp(linea, "OP_FAT:", 7) == 0) {
            uint32_t entrada = 0, valor = 0;
            if (sscanf(linea, "OP_FAT: Entrada 0x%x -> Valor 0x%x", &entrada, &valor) == 2) {
                agregar_mod_fat(actual, entrada, valor);
            }
        } else if (strncmp(linea, "OP_WRITE:", 9) == 0) {
            uint32_t bloque = 0;
            char *ptr_contenido = strstr(linea, "Contenido: ");
            if (sscanf(linea, "OP_WRITE: Bloque 0x%x", &bloque) == 1 && ptr_contenido != NULL) {
                ptr_contenido += strlen("Contenido: ");
                if (strlen(ptr_contenido) >= (size_t) configuracion.tam_bloque * 2) {
                    uint8_t *bytes_bloque = calloc(1, configuracion.tam_bloque);
                    if (hex_a_bytes(ptr_contenido, bytes_bloque, (uint32_t) configuracion.tam_bloque)) {
                        agregar_mod_write(actual, bloque, bytes_bloque);
                    }
                    free(bytes_bloque);
                }
            }
        } else if (sscanf(linea, "RECORD_COMMITED %u", &id_leido) == 1 && id_leido == actual->id) {
            actual->tiene_commit = true;
        } else if (sscanf(linea, "RECORD_APPLIED %u", &id_leido) == 1 && id_leido == actual->id) {
            actual->tiene_applied = true;
        }
    }

    free(linea);
    fseek(archivo_journal, 0, SEEK_END);
    return asientos;
}