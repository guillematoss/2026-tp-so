#include "plani_corto_plazo.h"
#include "plani_largo_plazo.h"
#include "plani_conexion.h"
#include "plani_algoritmo.h"
#include "plani_quantum.h"

void asignar_job_a_core(t_core_informacion *core, t_job *job) {
    core->job_en_ejecucion = job;
    cambiar_estado_job(job, ESTADO_EXEC);

    Paquete envio;
    crear_paquete(&envio, ENVIAR_JOB);
    buffer_agregar_uint32(&envio.payload, job->jid);
    buffer_agregar_registros(&envio.payload, &job->contexto);
    enviar_a_core(core, &envio);
    liberar_paquete(&envio);

    arrancar_quantum_si_corresponde(core->id_core, job->jid);
}

//lucas(4/9): aux para la parte de las syscalls de como tratar la devolucion ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void manejar_devolucion(uint32_t id_core, t_job *job, uint32_t motivo, t_registros *contexto) {
    t_core_informacion *core = core_por_id(id_core);
    job->contexto = *contexto;//lucas(4/9): IMPORTANTE guardar el contexto actualizaado
    cerrar_rafaga(job);
    if (core != NULL) liberar_core(core);

    switch (motivo) {
    case MOTIVO_EXIT:
        cambiar_estado_job(job, ESTADO_EXIT);
        log_fin_de_job(job, "FIN_NORMAL");
        avisar_finalizacion_a_placa(job->jid); //lucas(4/9): en el .h explico
        destruir_job(job);
        break;

    case MOTIVO_FIN_QUANTUM:
        log_info(logger, "## (%u) - Desalojado por fin de quantum", job->jid);
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
        break;

    //case MOTIVO_PAGE_FAULT pendiente.....

    default:
        log_warning(logger, "Motivo de devolucion desconocido: %u", motivo);
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
        break;
    }
}

//~~~~~~~~~~~~~~~~~~~ el hilo ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

static void planificar_corto_plazo(void) {
    while (1) {
        t_core_informacion *core = algun_core_libre();
        if (core == NULL) break;
        t_job *job = elegir_y_sacar_de_ready();
        if (job == NULL) break;
        asignar_job_a_core(core, job);
    }
}

static void *correr_planificador(void *argumentos) {
    (void)argumentos; //lucas(4/9): me tiraba warning
    while (1) {
        sem_wait(&sem_replanificar);
        planificar_largo_plazo();
        planificar_corto_plazo();
    }
    return NULL;
}

void iniciar_hilo_planificador(void) {
    pthread_t hilo_planificacion;
    pthread_create(&hilo_planificacion, NULL, correr_planificador, NULL);
    pthread_detach(hilo_planificacion);
}