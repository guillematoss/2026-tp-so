#ifndef PLANI_COLA_H_
#define PLANI_COLA_H_

#include <commons/collections/queue.h>
#include <semaphore.h>
#include "plani_job.h"

extern t_queue *cola_new; //lucas(1/9): de las commons, solo le vi sentido usar colas para el estado new
extern t_list *cola_ready;
extern t_list *cola_block;

extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_block;

extern sem_t sem_replanificar;

void inicializar_colas(void);

void agregar_a_new(t_job *job);
t_job *sacar_primero_de_new(void);

void agregar_a_ready(t_job *job);
t_job *elegir_y_sacar_de_ready(void);

void agregar_a_block(t_job *job);
t_job *sacar_de_block(uint32_t jid);
t_job *buscar_en_block(uint32_t jid);

uint32_t cantidad_en_new(void);
uint32_t cantidad_en_ready(void);
uint32_t cantidad_en_block(void);

#endif