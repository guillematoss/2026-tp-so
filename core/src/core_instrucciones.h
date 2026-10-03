#ifndef CORE_INSTRUCCIONES_H_
#define CORE_INSTRUCCIONES_H_

#include <utils/base.h>
#include "core_base.h"

void op_init_job(t_list *parametros);
void op_sum(t_list *parametros);
void op_sub(t_list *parametros);
void op_set(t_list *parametros);
void op_jnz(t_list *parametros);

uint32_t resolver_valor(char *str);


#endif