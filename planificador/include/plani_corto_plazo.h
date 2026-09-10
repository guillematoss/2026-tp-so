#ifndef PLANI_CORTO_PLAZO_H_
#define PLANI_CORTO_PLAZO_H_


#include "plani_core.h"

//lucas(4/9): va a levantar el hilo q duerme en sem_replanificar y corre los dos planificadores
//largo y corto plazo cada vez q algo cambia
void iniciar_hilo_planificador(void);

void asignar_job_a_core(t_core_informacion *core, t_job *job);

//lucas(4/9): el core devuelve el job, el motivo va a decidir que pasara con él, ponele:
//EXIT --> se destruye y avisa, FIN_QUANTUM --> vuelve a READY, pendiente...
//lucas(9/9): numero_de_pagina solo tien sentido si el motvo es PAGE_FAULT, en el resto va 0 xd
void manejar_devolucion(uint32_t id_core, t_job *job, uint32_t motivo, t_registros *contexto, uint32_t numero_de_pagina);

//lucas(9/9): aux sobre el manejo de bloqueo, lo uso para page fault, pero me puede ser util tmb para el checkpoint y los servicios (fijate si te sirven Franco xd)
void bloquear_job(t_job *job);
void desbloquear_job_a_ready(uint32_t jid);
void finalizar_job_bloqueado(uint32_t jid, const char *motivo);

#endif