#ifndef CORE_MMU_H_
#define CORE_MMU_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include "core_ejecucion.h"
#include "core_base.h"

bool op_requiere_mmu(t_op operacion);

t_traduccion_instruccion *validar_y_ejecutar_mmu(t_instruccion *instruccion, t_estado_ejecucion *estado);

t_traduccion_instruccion *traducir_direcciones(t_instruccion *instruccion, t_estado_ejecucion *estado);
t_traduccion_instruccion *traducir_direccion_syscall(t_instruccion *instruccion, t_estado_ejecucion *estado);

t_list *traducir_rango(uint32_t direccion_logica, uint32_t tamanio, t_estado_ejecucion *estado);

void liberar_traduccion(t_traduccion_instruccion *traduccion);

void cargar_registros_entrenamiento(t_instruccion *instruccion, t_traduccion_instruccion *traduccion);

#endif