#ifndef PLANI_SERVICIOS_H_
#define PLANI_SERVICIOS_H_

#include "plani_base.h"
#include "plani_core.h"
#include <semaphore.h>
#include <commons/collections/queue.h>

typedef struct {
    uint32_t jid;
    uint32_t tamanio;
    t_list *fragmentos;
    char *archivo;
} t_peticion_servicios;

extern sem_t sem_loader;
extern sem_t sem_labeler;
extern sem_t sem_logger;

extern pthread_mutex_t mutex_loader;
extern pthread_mutex_t mutex_labeler;
extern pthread_mutex_t mutex_logger;

extern t_queue *cola_loader;
extern t_queue *cola_labeler;
extern t_queue *cola_logger;

void iniciar_servicios(void);
void iniciar_hilo_loader(void);
void iniciar_hilo_labeler(void);
void iniciar_hilo_logger(void);

t_peticion_servicios *crear_peticion_servicio(uint32_t jid, uint32_t tamanio, t_list *fragmentos, char *archivo);
void solicitar_loader(t_peticion_servicios *peticion);
void solicitar_labeler(t_peticion_servicios *peticion);
void solicitar_logger(t_peticion_servicios *peticion);
//lucas(18/10): se llama cuando llega el DEVOLVER_JOB con MOTIVO_SYSCALL_BLOQUEANTE como laimagen que mande y el job ya esta en BLOCK xd
void despachar_peticion_pendiente(t_core_informacion *core);

#endif