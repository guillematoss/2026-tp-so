#include "plani_atencion.h"
#include "plani_conexion.h"
#include "plani_syscalls.h"

/*============================================
lucas(29/8): MENSAJE PARA EL CORE:  (cuando lo tengas, elimina este bloque de comentario xd)
por mi parte como servidor el handshake ya esta hecho, lo que estaria necesitando por parte del Core
es que me mandes un paquete con el op_code HANDSHAKE_CORE y su id adentro del payload como uint32, ten en cuienta
que tendremos varios cores con distintos id, y de paso asi te contexto con HANDSHAKE_OK para verificar la comunicacion
==========================================================
*/

//lucas(29/8): el Core debe de mandar su id en el payload, por el tema que puede haber varios, ademas para
//poder distinguirlos, devuelve false si el handshake falla, por el momento lo dejare como un bool despues veo si lo cambio
static bool recibir_handshake_del_core(int socket_cliente, op_code *tipo,uint32_t *id_core) {
    Paquete handshake;
    if (!recibir_paquete(socket_cliente, &handshake)) {
        liberar_paquete(&handshake);
        return false;
    }
    if (handshake.codigo_operacion != HANDSHAKE_CORE &&
        handshake.codigo_operacion != HANDSHAKE_CORE_INTERRUPCIONES) {//lucas(29/8): lo pongo para testear si realmente funca si mando cualquier cosa
        log_error(logger, "esperaba HANDSHAKE_CORE y me llego el op_code %d", handshake.codigo_operacion);
        liberar_paquete(&handshake);
        return false;
    }

    *tipo = handshake.codigo_operacion;
    *id_core = buffer_leer_uint32(&handshake.payload);
    liberar_paquete(&handshake);
    log_info(logger, "## Módulo: Core");
    log_debug(logger, "Core identificado con id %u", *id_core);
    return true;
}

//lucas(5/9): pag 11 dice que ante la desconexion de un core, el JOB q estuviera ejecutando
//en el debera volver al estado READY
static void manejar_desconexion_del_core(t_core_informacion *core, uint32_t id_core) {
    log_warning(logger, "El Core %u se desconecto", id_core);
    if (core == NULL) return;

    t_job *job = core->job_en_ejecucion;
    if (job != NULL) {
        //lucas(12/10): pag 11 menciona que sus paginas quedaron lockeadas y el core ya no esta para avisar
        solicitar_deslockeo_de_paginas(job->jid);
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
    }
    core->job_en_ejecucion = NULL;
    core->socket_datos = -1; //lucas(5/9): asi el_core_esta_libre lo descarta
    core->socket_interrupcion = -1;
}

void *atender_core(void *argumento) {
    int socket_cliente = *(int *)argumento;
    free(argumento);

    op_code tipo_de_handshake;
    uint32_t id_core;
    if (!recibir_handshake_del_core(socket_cliente, &tipo_de_handshake, &id_core)) {
        liberar_conexion(socket_cliente);
        return NULL;
    }

    //lucas(5/9): el segundo socket es SOLO para mandarle interrupciones, por ahi nunca recibo
    //nada, asi que lo registro, contesto el OK y termino el hilo (el socket queda abierto)
    if (tipo_de_handshake == HANDSHAKE_CORE_INTERRUPCIONES) {
        registrar_socket_interrupcion(id_core, socket_cliente);
        enviar_codigo(socket_cliente, HANDSHAKE_OK);
        log_debug(logger, "Socket de interrupciones registrado para el Core %u", id_core);
        return NULL; //lucas(5/9): no liberamos la conexion, asi queda abierto para mandarle interrupciones despues
    }

    registrar_core(id_core, socket_cliente);
    t_core_informacion *core = core_por_socket(socket_cliente);
    enviar_codigo(socket_cliente, HANDSHAKE_OK);

    //lucas(29/8):LOOP de ATENCION para los pediddos del core por el momento, se usa como medio de transporte y el despacho
    while (1) {
        Paquete paquete;
        if (!recibir_paquete(socket_cliente, &paquete)) {
            liberar_paquete(&paquete);
            break;//eln core cerro la conexion
        }

        //lucas(4/9): la logica lo separo, y lo pondre en plani_syscalls
        if (!atender_operacion_de_core(core, id_core, paquete.codigo_operacion, &paquete.payload))
            log_warning(logger, "Core %u mando un op_code que no se atiende: %d", id_core, paquete.codigo_operacion);

        liberar_paquete(&paquete);
    }

    manejar_desconexion_del_core(core, id_core);
    liberar_conexion(socket_cliente);
    return NULL;
}