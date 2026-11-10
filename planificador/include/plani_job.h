#ifndef PLANI_JOB_H_
#define PLANI_JOB_H_

#include "plani_base.h"

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCK,
    ESTADO_EXIT
} estado_job;

typedef struct {
    t_temporal *tiempo_total_del_job;
    int64_t tiempo_total_en_new;
    int64_t tiempo_total_en_ready;
    int64_t tiempo_inicio_estado;
    uint32_t cantidad_total_syscalls;
    uint32_t cantidad_total_page_faults;
    uint32_t cantidad_total_ready_a_exec;
    uint32_t memoria_actual;
    uint32_t memoria_maxima;//lucas(1/9): para registrar el maximo por cada ALLOC basicamente
} t_estadisticas;

typedef struct {
    uint32_t jid;
    estado_job estado;
    char *archivo_instrucciones;
    t_registros contexto;
    t_estadisticas estadisticas;
    
    //lucas(1/9): auxiliares para el algoritmo HRRN
    double estimacion_de_rafaga;
    int64_t marca_de_llegada_a_ready;
    int64_t marca_de_inicio_de_rafaga;
} t_job;

t_job *crear_job(uint32_t jid, const char *archivo);
void destruir_job(t_job *job);
const char *estado_a_string(estado_job estado);

void cambiar_estado_job(t_job *job, estado_job nuevo_estado);
void log_fin_de_job(t_job *job, const char *motivo);

void registrar_asignacion_de_memoria(t_job *job, uint32_t bytes);
void registrar_liberacion_de_memoria(t_job *job, uint32_t bytes);

uint32_t cantidad_de_jobs_en_memoria(void); //lucas(9/11): para el grado de multiprogramacion

#endif