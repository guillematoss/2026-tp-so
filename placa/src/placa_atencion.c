#include "placa_atencion.h"
#include "placa_mem_instrucciones.h"
#include "placa_mem_usuario.h"

static void atender_planificador(int socket_planificador);
static void atender_core(int socket_core, uint32_t id_core);
static void despachar_operacion(int socket, Paquete *paquete, const char *origen);

void *atender_conexion(void *arg) {
    int socket_cliente = *(int *)arg;
    free(arg);

    Paquete handshake;
    if (!recibir_paquete(socket_cliente, &handshake)) {
        log_error(logger, "Error al recibir el paquete de handshake inicial");
        liberar_paquete(&handshake);
        liberar_conexion(socket_cliente);
        return NULL;
    }

    switch (handshake.codigo_operacion) {
        case HANDSHAKE_PLANIFICADOR:
            //-----------------
            //LOG OBLIGATORIO
            //-----------------
            log_info(logger, "## Modulo: Planificador");
            enviar_codigo(socket_cliente, HANDSHAKE_OK);
            liberar_paquete(&handshake);
            
     
            atender_planificador(socket_cliente);
            break;
        case HANDSHAKE_CORE: {
            
            uint32_t id_core = buffer_leer_uint32(&handshake.payload);
            //-----------------
            //LOG OBLIGATORIO
            //-----------------
            log_info(logger, "## Modulo: Core %u", id_core);
            
            
            enviar_codigo(socket_cliente, HANDSHAKE_OK);
            liberar_paquete(&handshake);

            uint32_t tam_pagina = memoria_usuario_obtener_tam_pagina();
            Paquete paquete_tam;
            crear_paquete(&paquete_tam, INFORMAR_TAM);
            buffer_agregar_uint32(&paquete_tam.payload,tam_pagina);
            enviar_paquete(socket_cliente, &paquete_tam);
            liberar_paquete(&paquete_tam);

            log_debug(logger, "Tamaño de pagina informado al core %u: %u bytes", id_core, tam_pagina);
            
            
            atender_core(socket_cliente, id_core);
            break;
        }
        default:
            log_error(logger, "Handshake fallido: op_code inesperado %d", handshake.codigo_operacion);
            liberar_paquete(&handshake);
            break;
    }
    

    liberar_conexion(socket_cliente);
    return NULL;
}

static void atender_planificador(int socket_planificador) {
    while (1) {
        Paquete paquete;
        if (!recibir_paquete(socket_planificador, &paquete)) {
            liberar_paquete(&paquete);
            break; 
        }
        despachar_operacion(socket_planificador, &paquete, "Planificador");
        liberar_paquete(&paquete);
    }
    log_info(logger, "Planificador desconectado");
}

static void atender_core(int socket_core, uint32_t id_core) {

    while (1) {
        Paquete paquete;
        if (!recibir_paquete(socket_core, &paquete)) {
            liberar_paquete(&paquete);
            break; 
        }
        char origen[64];
        snprintf(origen, sizeof(origen), "Core %u", id_core);
        despachar_operacion(socket_core, &paquete, origen);
        liberar_paquete(&paquete);
    }
    log_info(logger, "Core %u desconectado", id_core);
}

static void despachar_operacion(int socket, Paquete *paquete, const char *origen) {
    switch (paquete->codigo_operacion) {
        case CREAR_JOB: {

            // deserializo lo que mandó el planificador
            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            char *archivo = buffer_leer_string(&paquete->payload);

            log_debug(logger, "Solicitud CREAR_JOB recibida de %s: JID %u, Archivo '%s'",origen,jid,archivo);

            //llamo a instrucciones_crear_job para cargar el pseudocodigo

            resultado_operacion resultado = instrucciones_crear_job(jid, archivo);
            free(archivo);

            if(resultado== RESULTADO_OK){
                bool ok_memoria = memoria_usuario_crear_job (jid);
                if(!ok_memoria){
                    
                    //si falla al crear la tabla de paginas limpio instrucciones y aviso errorr
                    instrucciones_eliminar_job(jid);
                    resultado = RESULTADO_ERROR;
                }
            }

            if (resultado == RESULTADO_OK) {
                // ---------------
                // LOG OBLIGATORIO
                // ---------------
                log_info(logger, "## JID: %u - Job Creado", jid);
            }
            
            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_CREAR_JOB);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)resultado);

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;

        }

        case OBTENER_INSTRUCCION: {

            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t pc = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud OBTENER_INSTRUCCION  de %s: JID %u, PC %u", origen, jid, pc);

            char *instruccion = instrucciones_obtener(jid,pc);

            Paquete respuesta;
            crear_paquete(&respuesta, ENVIAR_INSTRUCCION);
            buffer_agregar_string(&respuesta.payload, instruccion != NULL ? instruccion : "");
            //Si la instruccion existe la mando, sino mando string vacío

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);

            if(instruccion != NULL){
                free(instruccion);
            }
            //libero la copia que manda instrucciones_obtener
            break;
        }

        case ASIGNAR_ESPACIO: {

            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud ASIGNAR_ESPACIO de %s: JID %u, Tamaño %u bytes", origen, jid, tamanio);

            uint32_t direccion_logica = 0;
            resultado_operacion resultado = memoria_usuario_asignar_espacio(jid, tamanio, &direccion_logica);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_ASIGNAR_ESPACIO);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)resultado);
            buffer_agregar_uint32(&respuesta.payload, direccion_logica);

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;
        }

        case LIBERAR_ESPACIO:{

            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t direccion_logica = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud LIBERAR_ESPACIO de %s: JID %u, Dir Logica %u", origen, jid, direccion_logica);

            uint32_t bytes_liberados = 0;
            resultado_operacion resultado = memoria_usuario_liberar_espacio(jid, direccion_logica, &bytes_liberados);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_LIBERAR_ESPACIO);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)resultado);
            buffer_agregar_uint32(&respuesta.payload, bytes_liberados);

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;

        }

        case OBTENER_MARCO: {

            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t nro_pagina = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud OBTENER_MARCO de %s: JID %u, Página %u", origen, jid, nro_pagina);

            uint32_t marco = 0;
            resultado_marco res = memoria_usuario_obtener_marco(jid, nro_pagina, &marco);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_OBTENER_MARCO);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)res);
            buffer_agregar_uint32(&respuesta.payload, marco);

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;

        }

        case FINALIZAR_JOB: {
            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            log_debug(logger, "Solicitud FINALIZAR_JOB recibida de %s: JID %u", origen, jid);

            instrucciones_eliminar_job(jid);
            memoria_usuario_finalizar_job(jid);

            break;
        }

        case CARGAR_PAGINA: {
            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t nro_pagina = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud CARGAR_PAGINA de %s: JID %u, Pagina %u", origen, jid, nro_pagina);

            resultado_operacion resultado = memoria_usuario_cargar_pagina(jid, nro_pagina);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_CARGAR_PAGINA);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)resultado);

            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;
        
        }

        case LEER_MEMORIA: {
            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t direccion_fisica = buffer_leer_uint32(&paquete->payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete->payload);

            log_debug(logger, "Solicitud LEER_MEMORIA de %s: JID %u, Dir Física %u, Tamaño %u", origen, jid, direccion_fisica, tamanio);

            void *buffer_lectura = calloc(1,tamanio);
            memoria_usuario_leer(jid, direccion_fisica, tamanio, buffer_lectura);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_LEER_MEMORIA);
            buffer_agregar(&respuesta.payload, buffer_lectura, tamanio);
            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            free(buffer_lectura);
            break;
        }

        case ESCRIBIR_MEMORIA: {

            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            uint32_t direccion_fisica = buffer_leer_uint32(&paquete->payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete->payload);

            void *contenido = malloc(tamanio);
            buffer_leer(&paquete->payload, contenido, tamanio);

            log_debug(logger, "Solicitud ESCRIBIR_MEMORIA de %s: JID %u, Dir Física %u, Tamaño %u", origen, jid, direccion_fisica, tamanio);

            resultado_operacion resultado = memoria_usuario_escribir(jid, direccion_fisica, tamanio, contenido);
            free(contenido);

            Paquete respuesta;
            crear_paquete(&respuesta, RESPUESTA_ESCRIBIR_MEMORIA);
            buffer_agregar_uint32(&respuesta.payload, (uint32_t)resultado);
            enviar_paquete(socket, &respuesta);
            liberar_paquete(&respuesta);
            break;


        }

        case DESLOCKEAR_PAGINAS: {
            uint32_t jid = buffer_leer_uint32(&paquete->payload);
            log_debug(logger, "Solicitud DESLOCKEAR_PAGINAS recibida  de %s: JID %u", origen, jid);

            memoria_usuario_deslockear(jid);

            break;
        }

        default:
            log_warning(logger, "%s mandó un op_code desconocido: %d", origen, paquete->codigo_operacion);
            break;
    }
}