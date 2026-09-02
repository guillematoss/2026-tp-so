#include "plani_job.h"

//lucas(1/9): calloc es goood, porque aparte de reservar memoria, me inicializa todos los campos, muy recomendable (para evitar hacerlo a mano)
//una vez inicializado, piso los valores 
t_job *crear_job(uint32_t jid, const char *archivo) {
    t_job *job = calloc(1, sizeof(t_job));
    job->jid = jid;
    job->archivo_instrucciones = strdup(archivo);
    job->estado = ESTADO_NEW;
    memset(&job->contexto, 0, sizeof(t_registros)); //lucas(1/9): basicamente seteo enn el espacio de memoria donde este
                                                    //contexto y le digo que le llene de bytes 0

    job->estadisticas.tiempo_total_del_job = temporal_create();
    job->estadisticas.tiempo_inicio_estado = 0;
    job->estimacion_de_rafaga = (double)configuracion.estimacion_inicial;

    log_info(logger, "## (%u) Se crea el Job - Estado: NEW", jid);
    return job;
}

void destruir_job(t_job *job) {
    temporal_destroy(job->estadisticas.tiempo_total_del_job);
    free(job->archivo_instrucciones);
    free(job);
}

const char *estado_a_string(estado_job estado) {
    switch (estado) {
        case ESTADO_NEW: return "NEW";
        case ESTADO_READY: return "READY";
        case ESTADO_EXEC: return "EXEC";
        case ESTADO_BLOCK: return "BLOCK";
        case ESTADO_EXIT: return "EXIT";
    }
    return "DESCONOCIDO";
}

void cambiar_estado_job(t_job *job, estado_job nuevo_estado) {
    int64_t tiempo_ahora = temporal_gettime(job->estadisticas.tiempo_total_del_job);
    int64_t tiempo_permanencia = tiempo_ahora - job->estadisticas.tiempo_inicio_estado; //lucas(1/9): para saber el tiempo que estuvo en cada estado

    //lucas(1/9): acumulo los tiempos para esos dos estados pq lo tengo que imprimir para las estadisticas
    if (job->estado == ESTADO_NEW) job->estadisticas.tiempo_total_en_new   += tiempo_permanencia;
    if (job->estado == ESTADO_READY) job->estadisticas.tiempo_total_en_ready += tiempo_permanencia;

    if (job->estado == ESTADO_READY && nuevo_estado == ESTADO_EXEC) {
        job->estadisticas.cantidad_total_ready_a_exec++;
        job->marca_de_inicio_de_rafaga = tiempo_ahora;
    }
    //lucas(1/9): por cada cambio de estado
    log_info(logger, "## (%u) Pasa del estado %s al estado %s", job->jid, estado_a_string(job->estado), estado_a_string(nuevo_estado));

    job->estado = nuevo_estado; //lucas(1/9): una vez imrpimido, actualizamos estado con el nuevo estado
    job->estadisticas.tiempo_inicio_estado = tiempo_ahora;
    if (nuevo_estado == ESTADO_READY) job->marca_de_llegada_a_ready = tiempo_ahora;
}

void log_fin_de_job(t_job *job, const char *motivo) {
    t_estadisticas *estadisticas = &job->estadisticas;
    //lucas(1/9): los pongo en orden de como estan redactado en la pag 12
    log_info(logger,"## (%u) finalizó su ejecución con motivo de %s. Estadísticas: "
        "Tiempo total: %ldms - Tiempo en READY: %ldms - Tiempo en NEW: %ldms - "
        "Memoria maxima: %u bytes - Syscalls: %u - Page Faults: %u - Transiciones READY=>EXEC: %u",
        job->jid, motivo, temporal_gettime(estadisticas->tiempo_total_del_job),
        estadisticas->tiempo_total_en_ready,
        estadisticas->tiempo_total_en_new,
        estadisticas->memoria_maxima,
        estadisticas->cantidad_total_syscalls,
        estadisticas->cantidad_total_page_faults,
        estadisticas->cantidad_total_ready_a_exec);
}

void registrar_asignacion_de_memoria(t_job *job, uint32_t bytes) {
    job->estadisticas.memoria_actual += bytes;
    //lucas(1/9): en el .h ya lo digo pero basicamente por cada alloc si la mem actual supera
    //a la mem max de ese entonces, entonces le registro ese nuevo valor, asi lo imprimo en el log_fin_de_job 
    if (job->estadisticas.memoria_actual > job->estadisticas.memoria_maxima)
        job->estadisticas.memoria_maxima = job->estadisticas.memoria_actual;
}