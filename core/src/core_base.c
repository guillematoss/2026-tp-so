#include "core_base.h"
#include "core_placa.h"

t_config *config; 
int socket_plani = -1;
int socket_interrupt = -1;
int socket_placa = -1;
int id_core;

void inicializar_core() {

    Paquete handshake;
    crear_paquete(&handshake, HANDSHAKE_CORE);
    buffer_agregar_uint32(&handshake.payload, id_core);

    Paquete handshake_interrupt;
    crear_paquete(&handshake_interrupt, HANDSHAKE_CORE_INTERRUPCIONES);
    buffer_agregar_uint32(&handshake_interrupt.payload, id_core);

    socket_plani = conectar_modulo_con_paquete(&handshake, config, "PLANIFICADOR");
    if (socket_plani == -1) exit(EXIT_FAILURE);

    socket_interrupt = conectar_modulo_con_paquete(&handshake_interrupt, config, "PLANIFICADOR");
    if (socket_interrupt == -1) exit(EXIT_FAILURE);
    log_info(logger, "## Conectado a Planificador exitosamente");

    socket_placa = conectar_modulo_con_paquete(&handshake, config, "PLACA");
    if (socket_placa == -1) exit(EXIT_FAILURE);
    log_info(logger, "## Conectado a Placa exitosamente");

    Paquete paquete;
    recibir_paquete(socket_placa, &paquete);

    if(paquete.codigo_operacion == INFORMAR_TAM) {
        tam_pagina = buffer_leer_uint32(&paquete.payload); 
        log_info(logger, "## Tamanio de pagina recibido: %d", tam_pagina);
    }

    liberar_paquete(&paquete);
    liberar_paquete(&handshake);
    liberar_paquete(&handshake_interrupt);

}

