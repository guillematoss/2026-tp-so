#ifndef CORE_PLACA_H_
#define CORE_PLACA_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include "core_instrucciones.h"
#include "core_ejecucion.h"
#include "core_base.h"

extern uint32_t tam_pagina;
extern uint32_t pag_page_fault;
extern bool pags_lockeadas;

uint32_t leer_valor_de_placa(t_list *fragmentos);
int solicitar_marco(uint32_t, uint32_t);
void *solicitar_lectura(uint32_t, uint32_t, uint32_t);

void escribir_valor_en_placa(uint32_t jid, t_list *fragmentos, uint8_t *datos);
void solicitar_escritura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, uint8_t *datos);

void solicitar_deslockeo(uint32_t jid);


#endif