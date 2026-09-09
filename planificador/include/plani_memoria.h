#ifndef PLANI_MEMORIA_H_
#define PLANI_MEMORIA_H_
//lucas(9/9): el Planificador como CLIENTE de la Placa para todo lo que sea memoria

#include "plani_base.h"

resultado_operacion pedir_asignacion_de_espacio(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica);
resultado_operacion pedir_liberacion_de_espacio(uint32_t jid, uint32_t direccion_logica, uint32_t *bytes_liberados);

#endif