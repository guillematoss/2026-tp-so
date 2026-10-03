#ifndef CORE_BASE_H_
#define CORE_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>
#include <utils/registros.h>
#include <utils/serializacion.h>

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

typedef struct {
    t_op operacion;
    t_list *parametros;
} t_instruccion;

typedef struct {
    bool job_ejecutando;
    motivo_devolucion motivo;
} t_estado_ejecucion;

typedef struct {
    uint32_t direccion_fisica;
    uint32_t tamanio;
} t_fragmento_fisico;

typedef struct {
    t_list *fragmentos;
} t_direccion_traducida;

typedef struct {
    t_direccion_traducida *direcciones[3];
} t_traduccion_instruccion;

extern t_config *config; 
extern int id_core;
extern int socket_plani;
extern int socket_interrupt;
extern int socket_placa;

void inicializar_core();

#endif