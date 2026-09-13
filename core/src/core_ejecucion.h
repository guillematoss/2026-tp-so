#ifndef CORE_EJECUCION_H_
#define CORE_EJECUCION_H_

#include <utils/registros.h>
#include "core_instrucciones.h"
#include <utils/conexion.h>

typedef struct {
    t_op operacion;
    t_list *parametros;
} t_instruccion;

typedef struct {
    bool job_ejecutando;
    motivo_devolucion motivo;
} t_estado_ejecucion;

void iniciar_ejecucion();
int esperar_jid();
void ciclo_de_instruccion();
void enviar_contexto_actualizado(motivo_devolucion);

char *fetch();
t_instruccion decode(char*);
void execute(t_instruccion, t_estado_ejecucion*);
void check_interrupt(t_estado_ejecucion*);

t_op string_a_operacion(char*);
void log_instruccion_ejecutada(char* ,t_instruccion);

void *escuchar_interrupciones(void *arg);


extern uint32_t jid_actual;
extern t_registros registros;

extern bool hay_interrupcion;

#endif