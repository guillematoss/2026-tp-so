#ifndef PLANI_CHECKPOINTS_H_
#define PLANI_CHECKPOINTS_H_
//lucas(15/10): las 3 syscalls de chheckpoints, las 3 BLOQUEAN al JOB, cuando llega el DEVOLVER_JOB el job ya esta en BLOCK y 
//recien ahi se lanza un hilo que habla con la placa y el storage

#include "plani_servicios.h" //lucas(19/10): reuso t_peticion_servicios (en "archivo" va el nombre del checkpoint)

void atender_checkpoint(t_peticion_servicios *peticion, op_code tipo);

#endif