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
static bool recibir_handshake_del_core(int socket_cliente, uint32_t *id_core) {
    Paquete handshake;
    if (!recibir_paquete(socket_cliente, &handshake)) {
        liberar_paquete(&handshake);
        return false;
    }
    if (handshake.codigo_operacion != HANDSHAKE_CORE) {//lucas(29/8): lo pongo para testear si realmente funca si mando cualquier cosa
        log_error(logger, "esperaba HANDSHAKE_CORE y me llego el op_code %d", handshake.codigo_operacion);
        liberar_paquete(&handshake);
        return false;
    }

    *id_core = buffer_leer_uint32(&handshake.payload);
    liberar_paquete(&handshake);
    log_info(logger, "## Módulo: Core");
    log_debug(logger, "Core identificado con id %u", *id_core);

    enviar_codigo(socket_cliente, HANDSHAKE_OK);
    registrar_core(*id_core, socket_cliente);
    return true;
}

void *atender_core(void *argumento) {
    int socket_cliente = *(int *)argumento;
    free(argumento);

    uint32_t id_core;
    if (!recibir_handshake_del_core(socket_cliente, &id_core)) {
        liberar_conexion(socket_cliente);
        return NULL;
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

    log_warning(logger, "El Core %u se desconecto", id_core);
    liberar_conexion(socket_cliente);
    return NULL;
}