#ifndef PLANI_ALGORITMOS_H_
#define PLANI_ALGORITMOS_H_

#include "plani_job.h"

typedef enum { //lucas(2/9): con enum es mas facil de manejar
    ALGORITMO_FIFO,
    ALGORITMO_RR,
    ALGORITMO_HRRN,
} algoritmo_planificacion;

void inicializar_algoritmos(void);
algoritmo_planificacion algoritmo_actual(void);
const char *nombre_del_algoritmo(void);

t_job *elegir_job_de_ready(t_list *cola_ready); //lucas(2/9): no olvidar devolver null si esya vacia la cola

void cerrar_rafaga(t_job *job);

#endif