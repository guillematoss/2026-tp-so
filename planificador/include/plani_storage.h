#ifndef PLANI_STORAGE_H_
#define PLANI_STORAGE_H_
//lucas(19/10): el plani como CLIENTE del STORAGE (igual que plani_memoria con la placa)

#include "plani_base.h"

resultado_operacion pedir_guardado_de_checkpoint(const char *nombre, const void *datos, uint32_t tamanio);
//lucas(19/10): devuelve los bytes malloqueados (el q llama hace free xd) y deja el tamaño en *tamanio, si el resultado no es OK devuelve NULL
void *pedir_carga_de_checkpoint(const char *nombre, uint32_t *tamanio, resultado_operacion *resultado);
resultado_operacion pedir_eliminacion_de_checkpoint(const char *nombre);

#endif