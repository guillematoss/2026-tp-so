#include "plani_conexion.h"
#include "plani_atencion.h"

 /*============================
lucas(29/8): MENSAJE PARA PLACA Y STORAGE:
de mi lado, conecto como cliente hacia ustedes dos, lo q necesito es q
me acepten el paquete con el op_code HANDSHAKE_PLANIFICADOR (viene con el payload
vacio ya que es solo para comenzar la comunicacion xd) y me contesten HANDSHAKE_OK, sin el ok
no puedo comenzar con la comunicacion (ademas el puerto que levanten tiene que ser el mismo que
tengo puesto en config o si quieren cambien el mio, como ustedes vean, lo copie del tp asi sin mas
=====================================================*/

static pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;

void conectar_con_modulos(void) {
    socket_placa = conectar_modulo(HANDSHAKE_PLANIFICADOR, config, "PLACA"); //en utils/conexion pueden chusmear en la parte de cliente
    if (socket_placa == -1) exit(EXIT_FAILURE);
    log_info(logger, "Conectado a PLACA exitosamente"); //lo dejo log_info por el momento, pero despues lo tengo que cambiar mas adelante a log_debug al igual que la mayoria

    socket_storage = conectar_modulo(HANDSHAKE_PLANIFICADOR, config, "STORAGE");
    if (socket_storage == -1) exit(EXIT_FAILURE);
    log_info(logger, "Conectado a STORAGE exitosamente");
}

bool consultar_a_placa(Paquete *pedido, Paquete *respuesta) { //lucas(3/9): func aux para solicitar_crear_job_en_placa por las dudas y para plani_memoria.c
    pthread_mutex_lock(&mutex_placa);
    enviar_paquete(socket_placa, pedido);
    bool llego = recibir_paquete(socket_placa, respuesta);
    pthread_mutex_unlock(&mutex_placa);
    liberar_paquete(pedido);
    return llego;
}

//lucas(4/9): enfocado para el op code CREAR_JOB
bool solicitar_crear_job_en_placa(uint32_t jid, const char *archivo) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, CREAR_JOB);
    //lucas(3/9): en el grupo de whatsapp en "diagramas" ahi dejo su estructura y que parte del enunciado lo saque (la img de PAYLOAD y OP_CODES)
    buffer_agregar_uint32(&pedido.payload, jid);
    buffer_agregar_string(&pedido.payload, archivo);
    if (!consultar_a_placa(&pedido, &respuesta)) { 
        liberar_paquete(&respuesta); 
        return false; 
    }

    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado == RESULTADO_OK;
}


static void avisar_a_placa(Paquete *aviso) {
    pthread_mutex_lock(&mutex_placa);
    enviar_paquete(socket_placa, aviso);
    pthread_mutex_unlock(&mutex_placa);
    liberar_paquete(aviso);
}

//lucas(4/9): pag 10 en planificaacion de largo plazo pide que al finalizar el job
//se liberen las estrcuturas asociadas de ese job en todo el sistema
void avisar_finalizacion_a_placa(uint32_t jid) {
    Paquete aviso;
    crear_paquete(&aviso, FINALIZAR_JOB);
    buffer_agregar_uint32(&aviso.payload, jid);
    avisar_a_placa(&aviso);
}

//lucas(12/10): pag 23 "La Placa ... etc" en resumen no devuelve nada, asi que lo mando y sigo (no me quedo con el mutex_placa)
void solicitar_deslockeo_de_paginas(uint32_t jid) {
    Paquete aviso;
    crear_paquete(&aviso, DESLOCKEAR_PAGINAS);
    buffer_agregar_uint32(&aviso.payload, jid);
    avisar_a_placa(&aviso);
    log_info(logger,"## (%u) - Deslockeo de páginas", jid);
}

void enviar_interrupcion_a_core(t_core_informacion *core) {
    if (core->socket_interrupcion == -1) {
        log_warning(logger, "El Core %u no tiene socket de interrupcionn", core->id_core);
        return;
    }
    enviar_codigo(core->socket_interrupcion, INTERRUPCION);
}

//lucas(4/9): cada core tiene SU mutex pq dos hilos le escriben al mismo socket:
//el corto plazo (ENVIAR_JOB) y el hilo que atiende sus pedidos basicamente
bool enviar_a_core(t_core_informacion *core, Paquete *paquete) {
    pthread_mutex_lock(&core->mutex_envio);
    bool enviado = enviar_paquete(core->socket_datos, paquete);
    pthread_mutex_unlock(&core->mutex_envio);
    return enviado;
}

//~~~~~~~~~~~~servidor ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

void escuchar_cores(void) {
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    int socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Planificador escuchando en el puerto %s", puerto);

    while (1) {
        int *socket_cliente = malloc(sizeof(int)); //le mandamos al heap pa q no lo pisen
        *socket_cliente = esperar_cliente(socket_servidor);
        if (*socket_cliente == -1) { free(socket_cliente); 
            continue; }

        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, atender_core, socket_cliente);
        pthread_detach(hilo_atencion);
    }
}