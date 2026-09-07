#ifndef CORE_INSTRUCCIONES_H_
#define CORE_INSTRUCCIONES_H_

#include <utils/base.h>

typedef enum {
    OP_NOOP,
    OP_EXIT,
    OP_SET,
    OP_SUM,
    OP_SUB,
    OP_JNZ,
    OP_FORWARD,
    OP_BACKWARD,
    OP_UPDATE,
    OP_ALLOC,
    OP_FREE,
    OP_LOAD_BATCH,
    OP_LABEL,
    OP_REPORT,
    OP_SAVE_CHECKPOINT,
    OP_LOAD_CHECKPOINT,
    OP_DELETE_CHECKPOINT,
    OP_INIT_JOB
} t_op;

void op_init_job(t_list *parametros);
void op_sum(t_list *parametros);
void op_sub(t_list *parametros);
void op_set(t_list *parametros);
void op_jnz(t_list *parametros);

uint32_t resolver_valor(char *str);


#endif