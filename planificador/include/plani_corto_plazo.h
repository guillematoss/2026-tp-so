#ifndef PLANI_CORTO_PLAZO_H_
#define PLANI_CORTO_PLAZO_H_


#include "plani_core.h"

//lucas(4/9): va a levantar el hilo q duerme en sem_replanificar y corre los dos planificadores
//largo y corto plazo cada vez q algo cambia
void iniciar_hilo_planificador(void);

void asignar_job_a_core(t_core_informacion *core, t_job *job);

//lucas(4/9): el core devuelve el job, el motivo va a decidir que pasara con él, ponele:
//EXIT --> se destruye y avisa, FIN_QUANTUM --> vuelve a READY, pendiente...
void manejar_devolucion(uint32_t id_core, t_job *job, uint32_t motivo, t_registros *contexto);

#endif