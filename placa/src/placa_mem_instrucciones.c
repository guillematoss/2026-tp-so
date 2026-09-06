#include "placa_mem_instrucciones.h"
#include <commons/collections/dictionary.h> // es una tabla de hash
#include <commons/collections/list.h>

// JID (uint32_t) -> t_list* de char* (una línea es una instrucción)
static t_dictionary *instrucciones_por_job;
static pthread_mutex_t mutex_instrucciones;



static char *clave_de(uint32_t jid) {
    char *clave = string_new();
    string_append_with_format(&clave, "%u", jid);
    return clave; // el que llama hace free()
}

static char *construir_ruta(const char *archivo) {
    char *path_base = config_get_string_value(config, "PATH_INSTRUCCIONES");
    char *ruta = string_new();
    string_append(&ruta, path_base);

    // por las dudas el config no venga con '/' al final
    size_t len = strlen(path_base);
    if (len > 0 && path_base[len - 1] != '/') {
        string_append(&ruta, "/");
    }
    string_append(&ruta, (char *)archivo); //casteo
    return ruta; // el que llama hace free()
}

static void destruir_lista_instrucciones(void *lista) {
    list_destroy_and_destroy_elements((t_list *)lista, free);
}




void instrucciones_inicializar(void) {
    instrucciones_por_job = dictionary_create();
    pthread_mutex_init(&mutex_instrucciones, NULL);
}

resultado_operacion instrucciones_crear_job(uint32_t jid, const char *archivo) {
    char *ruta = construir_ruta(archivo);
    FILE *pseudocodigo = fopen(ruta, "r");

    if (pseudocodigo == NULL) {
        resultado_operacion resultado =
            (errno == ENOENT) ? RESULTADO_NO_EXISTE : RESULTADO_ERROR;

        log_error(logger, "JID: %u - No se pudo abrir el archivo de instrucciones: %s (errno %d)",
                  jid, ruta, errno);
        free(ruta);
        return resultado;
    }

    t_list *instrucciones = list_create();
    char *linea = NULL;
    size_t capacidad = 0;
    ssize_t leidos;

    while ((leidos = getline(&linea, &capacidad, pseudocodigo)) != -1) {
        if (leidos > 0 && linea[leidos - 1] == '\n') linea[--leidos] = '\0';
        if (leidos > 0 && linea[leidos - 1] == '\r') linea[--leidos] = '\0';
        if (leidos == 0) continue;
        list_add(instrucciones, strdup(linea));
    }

    free(linea);
    fclose(pseudocodigo);
    free(ruta);

    char *clave = clave_de(jid);
    pthread_mutex_lock(&mutex_instrucciones);
    dictionary_put(instrucciones_por_job, clave, instrucciones);
    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave);

    log_info(logger, "JID: %u - Memoria de instrucciones cargada (%d instrucciones)",
              jid, list_size(instrucciones));

    return RESULTADO_OK;
}

char *instrucciones_obtener(uint32_t jid, uint32_t pc) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_instrucciones);
    t_list *instrucciones = dictionary_get(instrucciones_por_job, clave);
    char *copia = NULL;
    if (instrucciones != NULL && pc < (uint32_t)list_size(instrucciones)) {
        char *original = list_get(instrucciones, pc);
        copia = strdup(original); // copia en el lock -> independiente
    }
    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave);

    if (copia == NULL) {
        log_warning(logger, "JID: %u - PC %u fuera de rango o Job inexistente", jid, pc);
        return NULL;
    }

    // ---------------
    // LOG OBLIGATORIO
    //----------------
    log_info(logger, "## JID: %u - Obtener instrucción: %u - Instrucción: %s", jid, pc, copia);
    return copia;
}

void instrucciones_eliminar_job(uint32_t jid) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_instrucciones);
    t_list *instrucciones = dictionary_remove(instrucciones_por_job, clave);
    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave);

    if (instrucciones != NULL) {
        list_destroy_and_destroy_elements(instrucciones, free);
    }
}

void instrucciones_destruir(void) {
    pthread_mutex_lock(&mutex_instrucciones);
    dictionary_destroy_and_destroy_elements(instrucciones_por_job, destruir_lista_instrucciones);
    pthread_mutex_unlock(&mutex_instrucciones);
    pthread_mutex_destroy(&mutex_instrucciones);
}