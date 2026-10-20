#ifndef PLACA_OFFLOAD_H_
#define PLACA_OFFLOAD_H_

#include "placa_base.h"

void offload_inicializar(void);
void offload_destruir(void);

/* Reserva cantidad_paginas slots libres para el job
Si hay espacio,llena slots_resultado (tamaño >= cantidad_paginas) con los índices asignados y devuelve true
Si no alcanza el espacio -> no modifica nada y devuelve false       */
bool offload_reservar_paginas(uint32_t jid, uint32_t cantidad_paginas, uint32_t *slots_resultado);
void offload_liberar_paginas(uint32_t jid, uint32_t *slots, uint32_t cantidad_paginas);

// Lee TAM_PAGINA bytes del slot indicado hacia destino (ya alocado por el llamador). Aplica RETARDO_OFFLOAD
void offload_leer_pagina(uint32_t slot, void *destino);

// Escribe TAM_PAGINA bytes desde origen hacia el slot indicado. Aplica RETARDO_OFFLOAD
void offload_escribir_pagina(uint32_t slot, const void *origen);


void offload_obtener_ocupacion(uint32_t *ocupados_out, uint32_t *totales_out);

#endif