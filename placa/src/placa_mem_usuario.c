#include "placa_mem_usuario.h"
#include <commons/collections/dictionary.h>

// Una entrada de la tabla de páginas de un Job.
typedef struct {
    bool presente;   //si esta cargada en algún marco
    uint32_t marco;  //válido si esta presente
    bool lockeada;   //mientras un Core/Syscall la usa
} t_pagina;

// La tabla de páginas de un Job
typedef struct {
    uint32_t cantidad_paginas; //cuantas páginas tiene reservadas el job
    t_pagina *paginas;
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

    dictionary_put((tablas_por_job, clave, tabla));
    pthread_mutex_unlock(&mutex_memoria);
    free(clave);

    log_debug((logger, "JID:  %u - Tabla de paginas inicializada", jid));
    return true;
}