#include "plani_servicios.h" 
#include "plani_conexion.h"
#include "plani_base.h"
#include "plani_memoria.h"
#include "plani_corto_plazo.h"
#include <readline/readline.h>
#include "plani_checkpoint.h"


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

static void log_inicio_servicio(uint32_t jid, char *servicio) {
    log_info(logger, "## (%u) inicia %s", jid, servicio);
}

static void log_fin_servicio(uint32_t jid, char *servicio) {
    log_info(logger, "## (%u) finalizó %s y pasa a READY", jid, servicio);
}

static char *bytes_a_hex(const uint8_t *buffer, uint32_t tamanio) {
    char *hex = malloc(tamanio * 2 + 1);
    for (uint32_t i = 0; i < tamanio; i++) {
        sprintf(hex + i * 2, "%02X", buffer[i]);
    }
    return hex;
}

static char* leer_archivo_batch(char *archivo, uint32_t tamanio) {
    char *path = string_from_format("%s/%s", configuracion.path_datos, archivo);
    FILE *batch = fopen(path, "rb");
    free(path);

    if (batch == NULL) {
        return NULL;
    }

    void *contenido = calloc(tamanio, 1);
    if (contenido == NULL) {
        fclose(batch);
        return NULL;
    }

    fread(contenido, 1, tamanio, batch);
    
    fclose(batch);

    return contenido;
}

static void *correr_loader(void *argumentos) {
    (void)argumentos;
    while (1) {
        sem_wait(&sem_loader);
        pthread_mutex_lock(&mutex_loader);
        t_peticion_servicios *peticion = queue_pop(cola_loader);
        pthread_mutex_unlock(&mutex_loader);

        log_inicio_servicio(peticion->jid, "LOADER");

        usleep(configuracion.retardo_loader * 1000);

        void *datos = leer_archivo_batch(peticion->archivo, peticion->tamanio);
        if (datos == NULL) {
            datos = calloc(peticion->tamanio, 1);
        }

        escribir_bytes_en_placa(peticion->jid, peticion->fragmentos, datos);
        free(datos);

        solicitar_deslockeo_de_paginas(peticion->jid); 
        log_fin_servicio(peticion->jid, "LOADER");  
        desbloquear_job_a_ready(peticion->jid);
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

        log_inicio_servicio(peticion->jid, "LABELER");

        log_info(logger, "## (%u) - Ingrese %u caracteres:", peticion->jid, peticion->tamanio);

        char *linea = readline("> ");

        uint8_t *datos = calloc(peticion->tamanio, 1);
        if (linea != NULL) {
            uint32_t largo = strlen(linea);
            uint32_t cantidad = largo;
            
            if(peticion->tamanio < largo) {
                cantidad = peticion->tamanio;
            }

            memcpy(datos, linea, cantidad);               
            free(linea);
        }
        
        escribir_bytes_en_placa(peticion->jid, peticion->fragmentos, datos);
        free(datos);

        solicitar_deslockeo_de_paginas(peticion->jid);
        log_fin_servicio(peticion->jid, "LABELER");
        desbloquear_job_a_ready(peticion->jid);
        destruir_peticion_servicio(peticion);
    }
    return NULL;
}

static void *correr_logger(void *argumentos) {
    (void)argumentos;

    t_log *logger_reportes = log_create(configuracion.path_reportes, "REPORTES", false, LOG_LEVEL_INFO);

    if (logger_reportes == NULL) {
        log_error(logger, "## No se pudo crear el archivo de reportes");
        return NULL;
    }

    while (1) {
        sem_wait(&sem_logger);
        pthread_mutex_lock(&mutex_logger);
        t_peticion_servicios *peticion = queue_pop(cola_logger);
        pthread_mutex_unlock(&mutex_logger);

        log_inicio_servicio(peticion->jid, "LOGGER");
    
        uint8_t *buffer = leer_bytes_de_placa(peticion->jid, peticion->fragmentos, peticion->tamanio);
        
        if (buffer != NULL) {
            char *hex = bytes_a_hex(buffer, peticion->tamanio);
            log_info(logger_reportes, "## (%u) - %s", peticion->jid, hex);
            free(hex);
            free(buffer);
        }

        solicitar_deslockeo_de_paginas(peticion->jid);
        log_fin_servicio(peticion->jid, "LOGGER");
        desbloquear_job_a_ready(peticion->jid);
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

//lucas(18/10): le da al Servicio la peticion q quedo guardada en el core
void despachar_peticion_pendiente(t_core_informacion *core) {
    t_peticion_servicios *peticion = core->peticion_pendiente;
    if (peticion == NULL) {
        log_warning(logger, "llego un DEVOLVER_JOB por syscall bloqueante sin peticion pendiente (Core %u)", core->id_core);
        return;
    }
    switch (core->servicio_pendiente) {
        case SYSCALL_LOAD_BATCH: solicitar_loader(peticion);  break;
        case SYSCALL_LABEL: solicitar_labeler(peticion); break;
        case SYSCALL_REPORT: solicitar_logger(peticion);  break;
        //lucas(19/10): los checkpoints no tienen cola, cada uno corre en su propio hilo
        case SYSCALL_SAVE_CHECKPOINT:
        case SYSCALL_LOAD_CHECKPOINT:
        case SYSCALL_DELETE_CHECKPOINT: atender_checkpoint(peticion, core->servicio_pendiente);
        break;
        default: log_warning(logger, "Servicio pendiente desconocido: %d", core->servicio_pendiente); 
        break;
    }
    core->peticion_pendiente = NULL;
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
