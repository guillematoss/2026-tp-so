#ifndef CORE_EJECUCION_H_
#define CORE_EJECUCION_H_

#include <utils/registros.h>
#include "core_instrucciones.h"
#include <utils/conexion.h>
#include "core_mmu.h"
#include "core_base.h"


void iniciar_ejecucion();
bool esperar_jid();
void ciclo_de_instruccion();
void enviar_contexto_actualizado(motivo_devolucion);

char *fetch();
t_instruccion decode(char*, t_estado_ejecucion*);
void execute(t_instruccion, t_traduccion_instruccion*, t_estado_ejecucion*);
void check_interrupt(t_estado_ejecucion*);

t_op string_a_operacion(char*);
void log_instruccion_ejecutada(char* ,t_instruccion);

bool op_requiere_mmu(t_op);

void *escuchar_interrupciones(void *arg);


extern uint32_t jid_actual;
extern t_registros registros;

extern bool hay_interrupcion;

#endif