#include "plani_syscalls.h"
#include "plani_conexion.h"
#include "plani_corto_plazo.h"

//lucas(5/9): aux, todas mis respuestas al core arrancan con [resultado] xd
static void responder_al_core(t_core_informacion *core, op_code codigo, uint32_t resultado, uint32_t dato_extra, bool con_extra) {
    Paquete respuesta;
    crear_paquete(&respuesta, codigo);
    buffer_agregar_uint32(&respuesta.payload, resultado);
    if (con_extra) buffer_agregar_uint32(&respuesta.payload, dato_extra);
    enviar_a_core(core, &respuesta);
    liberar_paquete(&respuesta);
}

bool atender_operacion_de_core(t_core_informacion *core, uint32_t id_core, op_code operacion, Buffer *pedido) {
    switch (operacion) {

    case DEVOLVER_JOB: { //lucas(4/9): pensandolo bien no es una syscall, pero fue
        uint32_t jid = buffer_leer_uint32(pedido);
        uint32_t motivo = buffer_leer_uint32(pedido);
        t_registros contexto;
        buffer_leer_registros(pedido, &contexto);
        t_job *job = core->job_en_ejecucion;
        if (job != NULL && job->jid == jid)
            manejar_devolucion(id_core, job, motivo, &contexto);
        break;
    }
    //lucas(5/9):no bloquea al padre, creo el hijo, lo mando a NEW
    //y le contesto al ccore enseguida asi sigue ejecutando
    case SYSCALL_INIT_JOB: {
        uint32_t jid = buffer_leer_uint32(pedido);
        char *archivo = buffer_leer_string(pedido);

        if (core->job_en_ejecucion != NULL)
            core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: INIT_JOB", jid);

        t_job *hijo = crear_job(proximo_jid(), archivo);
        //lucas(5/9): me guardo el jid ANTES de encolarlo, pq agregar_a_new despierta
        //al planificador y el hijo podria ejecutar y destruirse antes de que lo lea xd
        uint32_t jid_del_hijo = hijo->jid;
        agregar_a_new(hijo);
        free(archivo);

        responder_al_core(core, RESPUESTA_INIT_JOB, RESULTADO_OK, jid_del_hijo, true); //lucas(5/9): le dedico una func aux para que sea mas legible
        break;
    }

    default:
        return false;
    }
    return true;
}