#ifndef CORE_PLACA_H_
#define CORE_PLACA_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include "core_instrucciones.h"
#include "core_ejecucion.h"
#include "core_base.h"

extern uint32_t tam_pagina;
extern uint32_t pag_page_fault;

uint32_t leer_valor_de_placa(t_list *fragmentos);
int solicitar_marco(uint32_t, uint32_t);
void *solicitar_lectura(uint32_t, uint32_t, uint32_t);


#endif