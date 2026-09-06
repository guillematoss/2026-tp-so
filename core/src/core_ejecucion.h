#ifndef CORE_EJECUCION_H_
#define CORE_EJECUCION_H_

#include <utils/base.h>
#include <utils/conexion.h>
#include "core_instrucciones.h"


typedef struct {
    t_op operacion;
    t_list *parametros;
} t_instruccion;

void iniciar_ejecucion();
int esperar_jid();
void ciclo_de_instruccion();
void enviar_contexto_actualizado();

char *fetch();

t_instruccion decode(char*);
t_op string_a_operacion(char*);

extern uint32_t jid_actual;

#endif