#include "plani_largo_plazo.h"
#include "plani_conexion.h"

//NEW -> READY

 //lucas(4/9): en el enunciado se menciona q los jobs inician sin memoria asignada, asi que no hace falta
 //ninguna verificacion sobre el espacio dispoible en placa, lo unico que pide es que placa cargue el pseudocodigo
void planificar_largo_plazo(void) {
    log_debug(logger, "Largo plazo: %u en NEW, %u en el sistema (grado maximo %u)",
        cantidad_en_new(), contar_jobs_en_sistema(), configuracion.grado_multiprogramacion);

    while (contar_jobs_en_sistema() < configuracion.grado_multiprogramacion) {
        t_job *job = sacar_primero_de_new(); //lucas(3/9): cola como pide el enunciado
        if (job == NULL) break;

        if (!solicitar_crear_job_en_placa(job->jid, job->archivo_instrucciones)) { //lucas(4/9): Si me llega RESULTADO_OK seria TRUE por eso lo niego
            log_error(logger, " (%u) la Placa no pudo cargar '%s': se finaliza el Job", job->jid, job->archivo_instrucciones);
            cambiar_estado_job(job, ESTADO_EXIT);
            log_fin_de_job(job, "ARCHIVO_INEXISTENTE"); //lucas(3/9): para mi log Fin de JOb
            destruir_job(job);
            continue;
        }
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
    }
}