#include "placa_mem_usuario.h"
#include "placa_offload.h"
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>

// Una entrada de la tabla de páginas de un Job.
typedef struct {
    bool presente;          // si está cargada en algún marco
    uint32_t marco;         // válido si está presente
    bool lockeada;          // mientras un Core/Syscall la usa
    uint32_t slot_offload;  // dónde está respaldada esta pág en el Offload
    bool asignada;          // false si nunca se asignó o si se liberó con FREE
    bool modificada;        // si está "sucia", hay que bajarla al Offload al reemplazarla
    bool uso;               // bit de uso (Clock-M)
    uint64_t ultimo_acceso; // reloj lógico (LRU)
} t_pagina;

typedef struct {
    uint32_t pagina_inicio;
    uint32_t cantidad_paginas;
    uint32_t tamanio_bytes;
} t_bloque;

// La tabla de páginas de un Job
typedef struct {
    uint32_t cantidad_paginas; // cuántas páginas tiene reservadas el job
    t_pagina *paginas;
    t_list *bloques;           // lista de t_bloque* reservados por el job
} t_tabla_paginas;

typedef struct {
    bool ocupado;
    uint32_t jid_dueño;
    uint32_t nro_pagina;
} t_marco;

typedef enum { REEMPLAZO_LRU, REEMPLAZO_CLOCK_M } t_algoritmo_reemplazo;

static void *memoria_datos; // los TAM_MEMORIA bytes reales
static t_marco *marcos;
static uint32_t cant_marcos;
static uint32_t tam_pagina;
static uint32_t retardo_memoria_ms;

// JID (como string) -> t_tabla_paginas*
static t_dictionary *tablas_por_job;

// protege marcos, tablas_por_job, reloj_logico y puntero_clock
static pthread_mutex_t mutex_memoria;

static t_algoritmo_reemplazo algoritmo_reemplazo;
static uint64_t reloj_logico = 0; // siempre se toca con mutex_memoria tomado
static uint32_t puntero_clock = 0; // idem


static uint64_t proximo_tick(void) {
    return ++reloj_logico;
}

static char *clave_de(uint32_t jid) {
    char *clave = string_new();
    string_append_with_format(&clave, "%u", jid);
    return clave; // el que llama hace free()
}

static void destruir_tabla_paginas(void *tabla_void) {
    t_tabla_paginas *tabla = (t_tabla_paginas *)tabla_void;
    list_destroy_and_destroy_elements(tabla->bloques, free);
    free(tabla->paginas); // ok liberar NULL si el job no reservó nada
    free(tabla);
}

// ---------- Helpers de reemplazo (todos asumen mutex_memoria TOMADO) ----------

static void *direccion_de_marco(uint32_t nro_marco) {
    return (uint8_t *)memoria_datos + (size_t)nro_marco * tam_pagina;
}

// Dado un marco ocupado, devuelve la pag del Job que lo esta usando
static t_pagina *pagina_de_marco(uint32_t nro_marco) {
    char *clave = clave_de(marcos[nro_marco].jid_dueño);
    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);
    if (tabla == NULL || marcos[nro_marco].nro_pagina >= tabla->cantidad_paginas)
        return NULL;
    return &tabla->paginas[marcos[nro_marco].nro_pagina];
}

static bool buscar_marco_libre(uint32_t *marco_resultado) {
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!marcos[i].ocupado) {
            *marco_resultado = i;
            return true;
        }
    }
    return false;
}

// LRU
static bool elegir_victima_lru(uint32_t *marco_victima) {
    bool encontrada = false;
    uint64_t menor_acceso = 0;

    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!marcos[i].ocupado) continue;
        t_pagina *pagina = pagina_de_marco(i);
        if (pagina == NULL || pagina->lockeada) continue;

        if (!encontrada || pagina->ultimo_acceso < menor_acceso) {
            encontrada = true;
            menor_acceso = pagina->ultimo_acceso;
            *marco_victima = i;
        }
    }
    return encontrada;
}

// Clock Modificado
static bool elegir_victima_clock_m(uint32_t *marco_victima) {
    for (int vuelta = 0; vuelta < 2; vuelta++) {

        // Pasada 1: (U=0, M=0), sin modificar bits
        for (uint32_t n = 0; n < cant_marcos; n++) {
            uint32_t i = (puntero_clock + n) % cant_marcos;
            if (!marcos[i].ocupado) continue;
            t_pagina *pagina = pagina_de_marco(i);
            if (pagina == NULL || pagina->lockeada) continue;

            if (!pagina->uso && !pagina->modificada) {
                *marco_victima = i;
                puntero_clock = (i + 1) % cant_marcos;
                return true;
            }
        }

        // Pasada 2: (U=0, M=1), bajando el bit de uso de las que va salteando
        for (uint32_t n = 0; n < cant_marcos; n++) {
            uint32_t i = (puntero_clock + n) % cant_marcos;
            if (!marcos[i].ocupado) continue;
            t_pagina *pagina = pagina_de_marco(i);
            if (pagina == NULL || pagina->lockeada) continue;

            if (!pagina->uso && pagina->modificada) {
                *marco_victima = i;
                puntero_clock = (i + 1) % cant_marcos;
                return true;
            }
            pagina->uso = false;
        }
    }
    return false; // todos los marcos están lockeados
}

static bool elegir_victima(uint32_t *marco_victima) {
    switch (algoritmo_reemplazo) {
        case REEMPLAZO_LRU:
            return elegir_victima_lru(marco_victima);
        case REEMPLAZO_CLOCK_M:
            return elegir_victima_clock_m(marco_victima);
    }
    return false;
}

// Desaloja la pag que ocupa nro_marco: la baja al Offload si esta modificada y la marca como no presente en la tabla de su job
static void desalojar_marco(uint32_t nro_marco) {
    t_pagina *victima = pagina_de_marco(nro_marco);

    if (victima != NULL) {
        // ---------------
        // LOG OBLIGATORIO
        // ---------------
        log_info(logger, "## Reemplazo - Marco: %u - JID Víctima: %u - Página Víctima: %u", nro_marco, marcos[nro_marco].jid_dueño, marcos[nro_marco].nro_pagina);

        if (victima->modificada) {
            offload_escribir_pagina(victima->slot_offload, direccion_de_marco(nro_marco));
            victima->modificada = false;
            // ---------------
            // LOG OBLIGATORIO
            // ---------------
            log_info(logger, "## JID: %u - Bajada al Offload - Página: %u", marcos[nro_marco].jid_dueño, marcos[nro_marco].nro_pagina);
        }
        victima->presente = false;
        victima->uso = false;
    }
    marcos[nro_marco].ocupado = false;
}

// Valida acceso a MF. Asume mutex_memoria TOMADO. Si es valido, devuelve la pag afectada en *pagina_resultado
static resultado_operacion validar_acceso(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, t_pagina **pagina_resultado) {
    char *clave = clave_de(jid);
    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL) {
        log_warning(logger, "JID: %u - acceso a memoria - el Job no existe", jid);
        return RESULTADO_NO_EXISTE;
    }

    uint64_t fin = (uint64_t)direccion_fisica + tamanio;
    if (tamanio == 0 || fin > (uint64_t)cant_marcos * tam_pagina) {
        log_error(logger, "JID: %u - acceso fuera de memoria (dir %u, tamaño %u)", jid, direccion_fisica, tamanio);
        return RESULTADO_ERROR;
    }

    uint32_t nro_marco = direccion_fisica / tam_pagina;
    uint32_t desplazamiento = direccion_fisica % tam_pagina;

    if ((uint64_t)desplazamiento + tamanio > tam_pagina) {
        log_error(logger, "JID: %u - el acceso (dir %u, tamaño %u) cruza el límite del marco %u", jid, direccion_fisica, tamanio, nro_marco);
        return RESULTADO_ERROR;
    }

    if (!marcos[nro_marco].ocupado || marcos[nro_marco].jid_dueño != jid) {
        log_error(logger, "JID: %u - el marco %u no está ocupado por este Job", jid, nro_marco);
        return RESULTADO_ERROR;
    }

    t_pagina *pagina = pagina_de_marco(nro_marco);
    if (pagina == NULL) {
        log_error(logger, "JID: %u - marco %u sin página asociada", jid, nro_marco);
        return RESULTADO_ERROR;
    }

    *pagina_resultado = pagina;
    return RESULTADO_OK;
}



void memoria_usuario_inicializar(void) {
    uint32_t tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    tam_pagina = config_get_int_value(config, "TAM_PAGINA");
    retardo_memoria_ms = config_get_int_value(config, "RETARDO_MEMORIA");
    cant_marcos = tam_memoria / tam_pagina;

    memoria_datos = calloc(1, tam_memoria);

    marcos = malloc(sizeof(t_marco) * cant_marcos);
    for (uint32_t i = 0; i < cant_marcos; i++) {
        marcos[i].ocupado = false;
    }

    tablas_por_job = dictionary_create();
    pthread_mutex_init(&mutex_memoria, NULL);

    char *algoritmo = config_get_string_value(config, "ALGORITMO_REEMPLAZO");
    if (strcmp(algoritmo, "LRU") == 0) {
        algoritmo_reemplazo = REEMPLAZO_LRU;
    } else if (strcmp(algoritmo, "CLOCK-M") == 0) {
        algoritmo_reemplazo = REEMPLAZO_CLOCK_M;
    } else {
        log_error(logger, "ALGORITMO_REEMPLAZO inválido: %s (valores: LRU, CLOCK-M)", algoritmo);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Memoria de Usuario inicializada: %u bytes, %u marcos de %u bytes",
              tam_memoria, cant_marcos, tam_pagina);
}

void memoria_usuario_destruir(void) {
    pthread_mutex_lock(&mutex_memoria);
    dictionary_destroy_and_destroy_elements(tablas_por_job, destruir_tabla_paginas);
    free(marcos);
    free(memoria_datos);
    pthread_mutex_unlock(&mutex_memoria);
    pthread_mutex_destroy(&mutex_memoria);
}

bool memoria_usuario_crear_job(uint32_t jid) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);
    if (dictionary_has_key(tablas_por_job, clave)) {
        pthread_mutex_unlock(&mutex_memoria);
        free(clave);
        return false; // ya existía
    }

    t_tabla_paginas *tabla = malloc(sizeof(t_tabla_paginas));
    tabla->cantidad_paginas = 0;
    tabla->paginas = NULL;
    tabla->bloques = list_create();

    dictionary_put(tablas_por_job, clave, tabla);
    pthread_mutex_unlock(&mutex_memoria);
    free(clave);

    log_debug(logger, "JID: %u - Tabla de paginas inicializada", jid);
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
        tabla->paginas[pagina_inicio + i].asignada = true;
        tabla->paginas[pagina_inicio + i].modificada = false;
        tabla->paginas[pagina_inicio + i].uso = false;
        tabla->paginas[pagina_inicio + i].ultimo_acceso = 0;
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

    // Primer for: SOLO busca el bloque, no toca páginas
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

    // Segundo for: libera las páginas del bloque
    for (uint32_t i = 0; i < cantidad_paginas_liberadas; i++) {
        t_pagina *pagina = &tabla->paginas[bloque_encontrado->pagina_inicio + i];
        slots_a_liberar[i] = pagina->slot_offload;
        if (pagina->presente) {
            marcos[pagina->marco].ocupado = false;
            pagina->presente = false;
        }
        pagina->asignada = false;
        pagina->modificada = false;
        pagina->lockeada = false;
        pagina->uso = false;
    }

    list_remove(tabla->bloques, index_encontrado);
    free(bloque_encontrado);

    pthread_mutex_unlock(&mutex_memoria);

    offload_liberar_paginas(jid, slots_a_liberar, cantidad_paginas_liberadas);
    free(slots_a_liberar);

    log_info(logger, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", jid, direccion_logica, tamanio_original);

    if (bytes_liberados != NULL) {
        *bytes_liberados = tamanio_original; // para pasárselo al Planificador
    }

    return RESULTADO_OK;
}

resultado_marco memoria_usuario_obtener_marco(uint32_t jid, uint32_t nro_pagina, uint32_t *marco_resultado) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL || nro_pagina >= tabla->cantidad_paginas || !tabla->paginas[nro_pagina].asignada) {
        pthread_mutex_unlock(&mutex_memoria);
        // Si por algún motivo el Core pide una página no reservada --> PF y queda como error
        log_error(logger, "JID: %u - OBTENER_MARCO - Job inexistente o página %u no asignada", jid, nro_pagina);
        return MARCO_PAGE_FAULT;
    }

    t_pagina *pagina = &tabla->paginas[nro_pagina];

    if (!pagina->presente) {
        pthread_mutex_unlock(&mutex_memoria);
        return MARCO_PAGE_FAULT;
    }

    pagina->lockeada = true;
    pagina->uso = true;
    pagina->ultimo_acceso = proximo_tick();
    uint32_t marco = pagina->marco;
    *marco_resultado = marco;

    pthread_mutex_unlock(&mutex_memoria);

    log_debug(logger, "JID: %u - OBTENER_MARCO - Página %u - Marco %u (lockeada)", jid, nro_pagina, marco);

    return MARCO_OK;
}

resultado_operacion memoria_usuario_cargar_pagina(uint32_t jid, uint32_t nro_pagina) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - CARGAR_PAGINA - el Job no existe", jid);
        return RESULTADO_NO_EXISTE;
    }
    if (nro_pagina >= tabla->cantidad_paginas || !tabla->paginas[nro_pagina].asignada) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - CARGAR_PAGINA - página %u no asignada", jid, nro_pagina);
        return RESULTADO_NO_EXISTE;
    }

    t_pagina *pagina = &tabla->paginas[nro_pagina];

    if (pagina->presente) { // ya estaba cargada, nada que hacer
        pthread_mutex_unlock(&mutex_memoria);
        return RESULTADO_OK;
    }

    uint32_t marco;
    if (!buscar_marco_libre(&marco)) {
        if (!elegir_victima(&marco)) {
            pthread_mutex_unlock(&mutex_memoria);
            log_error(logger, "JID: %u - CARGAR_PAGINA - no hay marcos libres ni reemplazables", jid);
            return RESULTADO_ERROR;
        }
        desalojar_marco(marco);
    }

    offload_leer_pagina(pagina->slot_offload, direccion_de_marco(marco));

    marcos[marco].ocupado = true;
    marcos[marco].jid_dueño = jid;
    marcos[marco].nro_pagina = nro_pagina;

    pagina->presente = true;
    pagina->marco = marco;
    pagina->lockeada = false;
    pagina->modificada = false;
    pagina->uso = true;
    pagina->ultimo_acceso = proximo_tick();

    pthread_mutex_unlock(&mutex_memoria);

    // ---------------
    // LOG OBLIGATORIO
    // ---------------
    log_info(logger, "## JID: %u - Subida a Memoria - Página: %u - Marco: %u", jid, nro_pagina, marco);

    return RESULTADO_OK;
}

resultado_operacion memoria_usuario_leer(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void *destino) {
    pthread_mutex_lock(&mutex_memoria);

    t_pagina *pagina = NULL;
    resultado_operacion resultado = validar_acceso(jid, direccion_fisica, tamanio, &pagina);
    if (resultado != RESULTADO_OK) {
        pthread_mutex_unlock(&mutex_memoria);
        return resultado;
    }

    memcpy(destino, (uint8_t *)memoria_datos + direccion_fisica, tamanio);
    pagina->uso = true;
    pagina->ultimo_acceso = proximo_tick();

    pthread_mutex_unlock(&mutex_memoria);

    usleep(retardo_memoria_ms * 1000);

    // ---------------
    // LOG OBLIGATORIO
    // ---------------
    log_info(logger, "## JID: %u - Lectura - Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);

    return RESULTADO_OK;
}

resultado_operacion memoria_usuario_escribir(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, const void *contenido) {
    pthread_mutex_lock(&mutex_memoria);

    t_pagina *pagina = NULL;
    resultado_operacion resultado = validar_acceso(jid, direccion_fisica, tamanio, &pagina);
    if (resultado != RESULTADO_OK) {
        pthread_mutex_unlock(&mutex_memoria);
        return resultado;
    }

    memcpy((uint8_t *)memoria_datos + direccion_fisica, contenido, tamanio);
    pagina->modificada = true;
    pagina->uso = true;
    pagina->ultimo_acceso = proximo_tick();

    pthread_mutex_unlock(&mutex_memoria);

    usleep(retardo_memoria_ms * 1000);

    // ---------------
    // LOG OBLIGATORIO
    // ---------------
    log_info(logger, "## JID: %u - Escritura - Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);

    return RESULTADO_OK;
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



void memoria_usuario_deslockear(uint32_t jid) {
    char *clave = clave_de(jid);

    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas *tabla = dictionary_get(tablas_por_job, clave);
    free(clave);

    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        log_warning(logger, "JID: %u - DESLOCKEAR - el Job no existe", jid);
        return;
    }

    for (uint32_t i = 0; i < tabla->cantidad_paginas; i++) {
        tabla->paginas[i].lockeada = false;
    }

    pthread_mutex_unlock(&mutex_memoria);

    log_debug(logger, "JID: %u - Páginas deslockeadas", jid);
}



void memoria_usuario_obtener_stats(t_stats_memoria *stats) {
    pthread_mutex_lock(&mutex_memoria);

    stats->marcos_totales = cant_marcos;
    stats->marcos_libres = 0;
    stats->marcos_lockeados = 0;
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!marcos[i].ocupado) {
            stats->marcos_libres++;
            continue;
        }
        t_pagina *pagina = pagina_de_marco(i);
        if (pagina != NULL && pagina->lockeada) stats->marcos_lockeados++;
    }
    stats->cantidad_jobs = dictionary_size(tablas_por_job);

    pthread_mutex_unlock(&mutex_memoria);
}

// dictionary_iterator no permite pasar contexto, así que uso una variable estática (siempre se toca con mutex_memoria tomado)
static void (*callback_listado)(uint32_t, uint32_t, uint32_t);

static void listar_un_job(char *clave, void *valor) {
    t_tabla_paginas *tabla = valor;
    uint32_t residentes = 0, totales = 0;
    for (uint32_t i = 0; i < tabla->cantidad_paginas; i++) {
        if (tabla->paginas[i].asignada) totales++;
        if (tabla->paginas[i].presente) residentes++;
    }
    callback_listado((uint32_t)strtoul(clave, NULL, 10), residentes, totales);
}

void memoria_usuario_listar_jobs(void (*callback)(uint32_t, uint32_t, uint32_t)) {
    pthread_mutex_lock(&mutex_memoria);
    callback_listado = callback;
    dictionary_iterator(tablas_por_job, listar_un_job);
    pthread_mutex_unlock(&mutex_memoria);
}