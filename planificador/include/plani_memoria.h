#ifndef PLANI_MEMORIA_H_
#define PLANI_MEMORIA_H_
//lucas(9/9): el Planificador como CLIENTE de la Placa para todo lo que sea memoria

#include "plani_base.h"

resultado_operacion pedir_asignacion_de_espacio(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica);
resultado_operacion pedir_liberacion_de_espacio(uint32_t jid, uint32_t direccion_logica, uint32_t *bytes_liberados);
//lucas(9/9):cuando un core informa page fault le pido a la placa que cargue la pagina
resultado_operacion pedir_carga_de_pagina(uint32_t jid, uint32_t numero_de_pagina);

void *solicitar_lectura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio);
uint8_t *leer_bytes_de_placa(uint32_t jid, t_list *fragmentos, uint32_t tamanio_total);

void solicitar_escritura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, uint8_t *datos);
void escribir_bytes_en_placa(uint32_t jid, t_list *fragmentos, uint8_t *datos);

#endif