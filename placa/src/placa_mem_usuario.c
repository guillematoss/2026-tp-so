#include "placa_mem_usuario.h"
#include "placa_offload.h"
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>

// Una entrada de la tabla de páginas de un Job.
typedef struct {
    bool presente;   //si esta cargada en algún marco
    uint32_t marco;  //válido si esta presente
    bool lockeada;   //mientras un Core/Syscall la usa
    uint32_t slot_offload; //donde esta respaldada esta pag en el offload
} t_pagina;

typedef struct {
    uint32_t pagina_inicio;
    uint32_t cantidad_paginas;
    uint32_t tamanio_bytes;
} t_bloque;

// La tabla de páginas de un Job
typedef struct {
    uint32_t cantidad_paginas; //cuantas páginas tiene reservadas el job
    t_pagina *paginas;
    t_list *bloques; //lista de t_bloque* que representan los bloques de memoria reservados por el job
} t_tabla_paginas;

typedef struct {
    bool ocupado;
    uint32_t jid_dueño;
    uint32_t nro_pagina;
} t_marco;



static void *memoria_datos; //los TAM_MEMORIA bytes reales
static t_marco *marcos;
static uint32_t cant_marcos;
static uint32_t tam_pagina;

// JID (como string) -> t_tabla_paginas*
static t_dictionary *tablas_por_job;

//protege tanto marcos como tablas_por_job
static pthread_mutex_t mutex_memoria;



static char *clave_de(uint32_t jid) {
    char *clave = string_new();
    string_append_with_format(&clave, "%u", jid);
    return clave; // el que llama hace free()
}

static void destruir_tabla_paginas(void *tabla_void) {
    t_tabla_paginas *tabla = (t_tabla_paginas *)tabla_void;
    list_destroy_and_destroy_elements(tabla->bloques, free);
    free(tabla->paginas); //ok liberar NULL si el job no reservo nada
    free(tabla);
}


void memoria_usuario_inicializar(void) {
    uint32_t tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    tam_pagina = config_get_int_value(config, "TAM_PAGINA");
    cant_marcos = tam_memoria / tam_pagina;

    memoria_datos = malloc(tam_memoria);

    marcos = malloc(sizeof(t_marco) * cant_marcos);
    for (uint32_t i = 0; i < cant_marcos; i++) {
        marcos[i].ocupado = false;
    }

    tablas_por_job = dictionary_create();
    pthread_mutex_init(&mutex_memoria, NULL);

    log_info(logger, "Memoria de Usuario inicializada: %u bytes, %u marcos de %u bytes",  tam_memoria, cant_marcos, tam_pagina);
}

void memoria_usuario_destruir(void) {
    pthread_mutex_lock(&mutex_memoria);
    dictionary_destroy_and_destroy_elements(tablas_por_job, destruir_tabla_paginas);
    free(marcos);
    free(memoria_datos);
    pthread_mutex_unlock(&mutex_memoria);
    pthread_mutex_destroy(&mutex_memoria);
}

//aca quise adelantar esta función para continuar con crear_job, no se si te correspondia a vos o no, si hay algo para corregirle hacelo sin problema

bool memoria_usuario_crear_job(uint32_t jid){
    char*  clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);
    if(dictionary_has_key(tablas_por_job, clave)){

        pthread_mutex_unlock(&mutex_memoria);
        free(clave);
        return false; //ya existía
    }

    t_tabla_paginas *tabla = malloc(sizeof(t_tabla_paginas));
    tabla->cantidad_paginas = 0;
    tabla->paginas = NULL;
    tabla->bloques = list_create(); //inicializo la lista de bloques vacía

    dictionary_put(tablas_por_job, clave, tabla);
    pthread_mutex_unlock(&mutex_memoria);
    free(clave);

    log_debug(logger, "JID:  %u - Tabla de paginas inicializada", jid);
    return true;
}



resultado_operacion memoria_usuario_asignar_espacio(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica_resultado) {
    if (tamanio == 0) {
        log_warning(logger, "JID: %u - ASIGNAR - tamaño inválido (0)", jid);
        return RESULTADO_ERROR;
    }

    char *clave = clave_de(jid);
    uint32_t cantidad_paginas_nuevas = (tamanio + tam_pagina - 1) / tam_pagina;

    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - ASIGNAR - el Job no existe", jid);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t *slots_nuevos = malloc(sizeof(uint32_t) * cantidad_paginas_nuevas);
    if (!offload_reservar_paginas(jid, cantidad_paginas_nuevas, slots_nuevos)) {
        pthread_mutex_unlock(&mutex_memoria);
        free(slots_nuevos);
        return RESULTADO_SIN_ESPACIO;
    }

    uint32_t pagina_inicio = tabla->cantidad_paginas;
    t_pagina *nuevo_arreglo = realloc(tabla->paginas, sizeof(t_pagina) * (tabla->cantidad_paginas + cantidad_paginas_nuevas));

    if (nuevo_arreglo == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        offload_liberar_paginas(jid, slots_nuevos, cantidad_paginas_nuevas);
        free(slots_nuevos);
        log_error(logger, "JID: %u - ASIGNAR - malloc/realloc falló", jid);
        return RESULTADO_ERROR;
    }
    tabla->paginas = nuevo_arreglo;

    for (uint32_t i = 0; i < cantidad_paginas_nuevas; i++) {
        tabla->paginas[pagina_inicio + i].presente = false;
        tabla->paginas[pagina_inicio + i].marco = 0;
        tabla->paginas[pagina_inicio + i].lockeada = false;
        tabla->paginas[pagina_inicio + i].slot_offload = slots_nuevos[i];
    }
    tabla->cantidad_paginas += cantidad_paginas_nuevas;
    free(slots_nuevos);

    t_bloque *bloque = malloc(sizeof(t_bloque));
    bloque->pagina_inicio = pagina_inicio;
    bloque->cantidad_paginas = cantidad_paginas_nuevas;
    bloque->tamanio_bytes = tamanio;
    list_add(tabla->bloques, bloque);

    pthread_mutex_unlock(&mutex_memoria);

    uint32_t direccion_logica = pagina_inicio * tam_pagina;
    *direccion_logica_resultado = direccion_logica;

    log_info(logger, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", jid, direccion_logica, tamanio);

    return RESULTADO_OK;
}

resultado_operacion memoria_usuario_liberar_espacio(uint32_t jid, uint32_t direccion_logica, uint32_t *bytes_liberados) {
    if (direccion_logica % tam_pagina != 0) {
        log_warning(logger, "JID: %u - LIBERAR - Dirección Lógica %u no está alineada a página", jid, direccion_logica);
        return RESULTADO_ERROR;
    }

    char *clave = clave_de(jid);
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - LIBERAR - el Job no existe", jid);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t pagina_inicio_buscada = direccion_logica / tam_pagina;
    t_bloque *bloque_encontrado = NULL;
    int index_encontrado = -1;

    for (int i = 0; i < list_size(tabla->bloques); i++) {
        t_bloque *b = list_get(tabla->bloques, i);
        if (b->pagina_inicio == pagina_inicio_buscada) {
            bloque_encontrado = b;
            index_encontrado = i;
            break;
        }
    }

    if (bloque_encontrado == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - LIBERAR - no existe asignación en Dirección Lógica %u", jid, direccion_logica);
        return RESULTADO_NO_EXISTE;
    }

    uint32_t cantidad_paginas_liberadas = bloque_encontrado->cantidad_paginas;
    uint32_t tamanio_original = bloque_encontrado->tamanio_bytes;
    uint32_t *slots_a_liberar = malloc(sizeof(uint32_t) * cantidad_paginas_liberadas);

    for (uint32_t i = 0; i < cantidad_paginas_liberadas; i++) {
        t_pagina *pagina = &tabla->paginas[bloque_encontrado->pagina_inicio + i];
        slots_a_liberar[i] = pagina->slot_offload;
        if (pagina->presente) {
            marcos[pagina->marco].ocupado = false;
            pagina->presente = false;
        }
    }

    list_remove(tabla->bloques, index_encontrado);
    free(bloque_encontrado);

    pthread_mutex_unlock(&mutex_memoria);

    offload_liberar_paginas(jid, slots_a_liberar, cantidad_paginas_liberadas);
    free(slots_a_liberar);
  
    log_info(logger, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", jid, direccion_logica, tamanio_original);

    if(bytes_liberados != NULL){
        *bytes_liberados = tamanio_original; //agregue que devuelva los bytes  que fueron liberados para poder pasarlos al planificador
    }

    return RESULTADO_OK;
}

resultado_marco memoria_usuario_obtener_marco(uint32_t jid, uint32_t nro_pagina, uint32_t *marco_resultado) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL || nro_pagina >= tabla->cantidad_paginas) {
        pthread_mutex_unlock(&mutex_memoria);

        //Si por x motivo CORE pide una pagina que el JOB no reservo --> PF y queda loggeado como error
        log_error(logger, "JID: %u - OBTENER_MARCO - Job inexistente o página %u fuera de rango", jid, nro_pagina);
        return MARCO_PAGE_FAULT;
    }

    t_pagina *pagina = &tabla->paginas[nro_pagina];

    if (!pagina->presente) {
        pthread_mutex_unlock(&mutex_memoria);
        return MARCO_PAGE_FAULT;
    }

    pagina->lockeada = true;
    *marco_resultado = pagina->marco;

    pthread_mutex_unlock(&mutex_memoria);

    log_debug(logger, "JID: %u - OBTENER_MARCO - Página %u - Marco %u (lockeada)",
               jid, nro_pagina, pagina->marco);

    return MARCO_OK;
}

uint32_t memoria_usuario_obtener_tam_pagina(void) {
    return tam_pagina;
}

void memoria_usuario_finalizar_job(uint32_t jid){

    char *clave = clave_de(jid);
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_remove(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL){
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - FINALIZAR - el Job no existe en memoria de usuario", jid);
        return;
        
    }

    // cuento cuántas páginas quedan activas en los bloques que no se liberaron con FREE
    uint32_t paginas_activas = 0;
    for (int i = 0; i < list_size(tabla->bloques); i++){
        t_bloque *b = list_get(tabla->bloques, i);
        paginas_activas += b->cantidad_paginas;
    }

    // si tenía bloques activos, liberamos sus marcos en RAM y sus slots en Offload
    if (paginas_activas  > 0) {
        uint32_t *slots_a_liberar = malloc(sizeof(uint32_t) * paginas_activas);
        uint32_t index_slot = 0;

        for (int i = 0; i < list_size(tabla->bloques); i++){

            t_bloque *b = list_get(tabla->bloques, i);

            for(uint32_t p = 0; p < b->cantidad_paginas; p++){

                t_pagina *pagina = &tabla->paginas[b->pagina_inicio + p];
                slots_a_liberar[index_slot++] = pagina->slot_offload;

                if(pagina->presente){
                    marcos[pagina->marco].ocupado = false;
                    pagina->presente = false;
                }
            }

        }
        pthread_mutex_unlock(&mutex_memoria);

        // liberamos en offload las páginas activas

        offload_liberar_paginas(jid, slots_a_liberar, paginas_activas);
        free(slots_a_liberar);
    }else{

        pthread_mutex_unlock(&mutex_memoria);
    }

    destruir_tabla_paginas(tabla);
    log_debug(logger, "JID: %u - Memoria de usuario liberada", jid);

}