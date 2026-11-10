#include "plani_syscalls.h"
#include "plani_conexion.h"
#include "plani_corto_plazo.h"
#include "plani_memoria.h"
#include "plani_servicios.h"

//lucas(5/9): aux, todas mis respuestas al core arrancan con [resultado] xd
static void responder_al_core(t_core_informacion *core, op_code codigo, uint32_t resultado, uint32_t dato_extra, bool con_extra) {
    Paquete respuesta;
    crear_paquete(&respuesta, codigo);
    buffer_agregar_uint32(&respuesta.payload, resultado);
    if (con_extra) buffer_agregar_uint32(&respuesta.payload, dato_extra);
    enviar_a_core(core, &respuesta);
    liberar_paquete(&respuesta);
}

//lucas(9/9): segun pag 22, si no hay espacio "se le debera informar al Planificador para
//que finalice el Job"
static void finalizar_job_por_error(t_core_informacion *core, t_job *job, const char *motivo) {
    cambiar_estado_job(job, ESTADO_EXIT);
    log_fin_de_job(job, motivo);
    avisar_finalizacion_a_placa(job->jid);
    liberar_core(core);
    destruir_job(job);
}


bool atender_operacion_de_core(t_core_informacion *core, uint32_t id_core, op_code operacion, Buffer *pedido) {
    switch (operacion) {

    case DEVOLVER_JOB: { //lucas(4/9): pensandolo bien no es una syscall, pero fue
        uint32_t jid = buffer_leer_uint32(pedido);
        uint32_t motivo = buffer_leer_uint32(pedido);
        uint32_t numero_de_pagina = 0;
        t_registros contexto;
        buffer_leer_registros(pedido, &contexto);
        //lucas(10/9): el nro de pagina solo viene si el motivo es page fault
        if (motivo == MOTIVO_PAGE_FAULT)
            numero_de_pagina = buffer_leer_uint32(pedido);
        t_job *job = core->job_en_ejecucion;
        if (job != NULL && job->jid == jid)
            manejar_devolucion(id_core, job, motivo, &contexto, numero_de_pagina);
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
    //lucas(9/9): ALLOC no bloquea: se lo derivo a la placa y le contesto al core enseguida xd
    case SYSCALL_ALLOC: {
        uint32_t jid = buffer_leer_uint32(pedido);
        uint32_t tamanio = buffer_leer_uint32(pedido);
        t_job *job = core->job_en_ejecucion;
        if (job != NULL) job->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: ALLOC", jid);

        uint32_t direccion_logica = 0;
        resultado_operacion resultado = pedir_asignacion_de_espacio(jid, tamanio, &direccion_logica);

        if (resultado == RESULTADO_SIN_ESPACIO) {
            log_error(logger, "(%u) ALLOC sin espacio en el offload: se finaliza el job", jid);
            responder_al_core(core, RESPUESTA_ALLOC, resultado, 0, true); //lucas(9/9): important6e avisarle, igual en el diagrama lo dejo claro
            if (job != NULL) finalizar_job_por_error(core, job, "SIN_ESPACIO");
            break;
        }

        //lucas(9/9): para la estadistica de memoria maxima
        if (job != NULL && resultado == RESULTADO_OK) registrar_asignacion_de_memoria(job, tamanio);
        responder_al_core(core, RESPUESTA_ALLOC, resultado, direccion_logica, true);
        break;
    }

    case SYSCALL_FREE: {
        uint32_t jid = buffer_leer_uint32(pedido);
        uint32_t direccion_logica = buffer_leer_uint32(pedido);
        t_job *job = core->job_en_ejecucion;
        if (job != NULL) job->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: FREE", jid);

        uint32_t bytes_liberados = 0;
        resultado_operacion resultado = pedir_liberacion_de_espacio(jid, direccion_logica, &bytes_liberados);

        //lucas(9/9): descuento de la memoria actual lo que la placa me dice que libero
        if (job != NULL && resultado == RESULTADO_OK)
            job->estadisticas.memoria_actual -= bytes_liberados;

        responder_al_core(core, RESPUESTA_FREE, resultado, 0, false);
        break;
    }

    case SYSCALL_LOAD_BATCH: {
        uint32_t jid = buffer_leer_uint32(pedido);
        char *nombre_archivo = buffer_leer_string(pedido);
        t_list *fragmentos = buffer_leer_fragmentos(pedido);
        uint32_t tamanio = tam_total_fragmentos(fragmentos);
        
        if (core->job_en_ejecucion != NULL) core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: LOAD_BATCH", jid);

        t_peticion_servicios *peticion = crear_peticion_servicio(jid, tamanio, fragmentos, nombre_archivo);
        free(nombre_archivo); //lucas(5/11): crear_peticion_servicio hace su propia copia
        //lucas(18/10): todavia NO se la doy al Servicio: el job sigue en EXEC hasta que llegue el DEVOLVER_JOB
        core->peticion_pendiente = peticion;
        core->servicio_pendiente = SYSCALL_LOAD_BATCH;

        break;
    }

    case SYSCALL_LABEL: {
        uint32_t jid = buffer_leer_uint32(pedido);
        t_list *fragmentos = buffer_leer_fragmentos(pedido);
        uint32_t tamanio = tam_total_fragmentos(fragmentos);
        
        if (core->job_en_ejecucion != NULL) core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: LABEL", jid);

        t_peticion_servicios *peticion = crear_peticion_servicio(jid, tamanio, fragmentos, NULL);
        core->peticion_pendiente = peticion;
        core->servicio_pendiente = SYSCALL_LABEL;

        break;
    }

    case SYSCALL_REPORT: {
        uint32_t jid = buffer_leer_uint32(pedido);
        t_list *fragmentos = buffer_leer_fragmentos(pedido);
        uint32_t tamanio = tam_total_fragmentos(fragmentos);
        if (core->job_en_ejecucion != NULL) core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: REPORT", jid);

        t_peticion_servicios *peticion = crear_peticion_servicio(jid, tamanio, fragmentos, NULL);
        //lucas(18/10): lo mismo
        core->peticion_pendiente = peticion;
        core->servicio_pendiente = SYSCALL_REPORT;

        break;
    }

    case SYSCALL_SAVE_CHECKPOINT:
    case SYSCALL_LOAD_CHECKPOINT: {
        uint32_t jid = buffer_leer_uint32(pedido);
        char *nombre = buffer_leer_string(pedido);
        t_list *fragmentos = buffer_leer_fragmentos(pedido);
        uint32_t tamanio = tam_total_fragmentos(fragmentos);
        if (core->job_en_ejecucion != NULL) core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        if (operacion == SYSCALL_SAVE_CHECKPOINT) {
            log_info(logger, "## (%u) - Solicitó syscall: SAVE_CHECKPOINT", jid);
        } else {
            log_info(logger, "## (%u) - Solicitó syscall: LOAD_CHECKPOINT", jid);
        }

        //lucas(19/10): reuso la peticion de los servicios, en "archivo" va el nombre del checkpoint
        core->peticion_pendiente = crear_peticion_servicio(jid, tamanio, fragmentos, nombre);
        core->servicio_pendiente = operacion;
        free(nombre); //crear_peticion_servicio hace su propia copia
        break;
    }

    case SYSCALL_DELETE_CHECKPOINT: {
        uint32_t jid = buffer_leer_uint32(pedido);
        char *nombre = buffer_leer_string(pedido);
        if (core->job_en_ejecucion != NULL) core->job_en_ejecucion->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: DELETE_CHECKPOINT", jid);

        //lucas(19/10):no toca memoria, asi que va sin fragmentos (lista vacia)
        core->peticion_pendiente = crear_peticion_servicio(jid, 0, list_create(), nombre);
        core->servicio_pendiente = SYSCALL_DELETE_CHECKPOINT;
        free(nombre);
        break;
    }


    default:
        return false;
    }
    return true;
}