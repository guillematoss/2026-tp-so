#include "plani_servicios.h" 
#include "plani_conexion.h"
#include "plani_base.h"
#include <commons/collections/queue.h>


sem_t sem_loader;
sem_t sem_labeler;
sem_t sem_logger;

pthread_mutex_t mutex_loader = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_labeler = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_logger = PTHREAD_MUTEX_INITIALIZER;

t_queue *cola_loader;
t_queue *cola_labeler;
t_queue *cola_logger;

static void iniciar_semaforos_servicios() {
    sem_init(&sem_loader, 0, 0);
    sem_init(&sem_labeler, 0, 0);
    sem_init(&sem_logger, 0, 0);
}

static void iniciar_colas_servicios(void) {
    cola_loader = queue_create();
    cola_labeler = queue_create();
    cola_logger = queue_create();
}

void iniciar_servicios(void) {
    iniciar_semaforos_servicios();
    iniciar_colas_servicios();
    iniciar_hilo_loader();
    iniciar_hilo_labeler();
    iniciar_hilo_logger();
}

static void destruir_peticion_servicio(t_peticion_servicios *peticion) {
    if (peticion == NULL) return;
    free(peticion->archivo);   
    list_destroy_and_destroy_elements(peticion->fragmentos, free);
    free(peticion);
}

static void *correr_loader(void *argumentos) {
    (void)argumentos;
    while (1) {
        sem_wait(&sem_loader);
        pthread_mutex_lock(&mutex_loader);
        t_peticion_servicios *peticion = queue_pop(cola_loader);
        pthread_mutex_unlock(&mutex_loader);
        solicitar_deslockeo_de_paginas(peticion->jid);   
        destruir_peticion_servicio(peticion);
    }
    return NULL;
}

static void *correr_labeler(void *argumentos) {
    (void)argumentos;
    while (1) {
        sem_wait(&sem_labeler);
        pthread_mutex_lock(&mutex_labeler);
        t_peticion_servicios *peticion = queue_pop(cola_labeler);
        pthread_mutex_unlock(&mutex_labeler);
        solicitar_deslockeo_de_paginas(peticion->jid);        
        destruir_peticion_servicio(peticion);
    }
    return NULL;
}

static void *correr_logger(void *argumentos) {
    (void)argumentos;

    t_log *logger_reportes = log_create(configuracion.path_reportes, "REPORTES", false, LOG_LEVEL_INFO);

    while (1) {
        sem_wait(&sem_logger);
        pthread_mutex_lock(&mutex_logger);
        t_peticion_servicios *peticion = queue_pop(cola_logger);
        pthread_mutex_unlock(&mutex_logger);
    
        //uint32_t valor = leer_valor_de_placa(peticion->fragmentos);

        solicitar_deslockeo_de_paginas(peticion->jid);   
        destruir_peticion_servicio(peticion);
    }
    return NULL;
}

void iniciar_hilo_loader(void) {
    pthread_t hilo_loader;
    pthread_create(&hilo_loader, NULL, correr_loader, NULL);
    pthread_detach(hilo_loader);
}

void iniciar_hilo_labeler(void) {
    pthread_t hilo_labeler;
    pthread_create(&hilo_labeler, NULL, correr_labeler, NULL);
    pthread_detach(hilo_labeler);
}

void iniciar_hilo_logger(void) {
    pthread_t hilo_logger;
    pthread_create(&hilo_logger, NULL, correr_logger, NULL);
    pthread_detach(hilo_logger);
}


t_peticion_servicios *crear_peticion_servicio(uint32_t jid, uint32_t tamanio, t_list *fragmentos, char *archivo) {
    t_peticion_servicios *peticion = malloc(sizeof(t_peticion_servicios));
    peticion->jid = jid;
    peticion->tamanio = tamanio;
    peticion->fragmentos = fragmentos;

    if (archivo != NULL) {
        peticion->archivo = strdup(archivo);
    } else {
        peticion->archivo = NULL;
    }

    return peticion;
}

void solicitar_loader(t_peticion_servicios *peticion) {
    pthread_mutex_lock(&mutex_loader);
    queue_push(cola_loader, peticion);
    pthread_mutex_unlock(&mutex_loader);
    
    sem_post(&sem_loader);
}

void solicitar_labeler(t_peticion_servicios *peticion) {
    pthread_mutex_lock(&mutex_labeler);
    queue_push(cola_labeler, peticion);
    pthread_mutex_unlock(&mutex_labeler);

    sem_post(&sem_labeler);
}

void solicitar_logger(t_peticion_servicios *peticion) {
    pthread_mutex_lock(&mutex_logger);
    queue_push(cola_logger, peticion);
    pthread_mutex_unlock(&mutex_logger);

    sem_post(&sem_logger);
}