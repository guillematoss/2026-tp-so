#include "core_placa.h"

uint32_t tam_pagina;
uint32_t pag_page_fault;

uint32_t leer_valor_de_placa(t_list *fragmentos) {
    uint32_t valor = 0;
    uint8_t *bytes_valor = (uint8_t *)&valor;
    int offset_en_valor = 0;

    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento_fisico *fragmento = list_get(fragmentos, i);

        void *contenido = solicitar_lectura(jid_actual, fragmento->direccion_fisica, fragmento->tamanio);

        log_info(logger, "## JID: %u - Acción: Lectura - Dirección Física: %u - Tamaño: %u",
                  jid_actual, fragmento->direccion_fisica, fragmento->tamanio);

        memcpy(bytes_valor + offset_en_valor, contenido, fragmento->tamanio);
        offset_en_valor += fragmento->tamanio;

        free(contenido);
    }

    return valor;
}

int solicitar_marco(uint32_t jid, uint32_t pag) {
    int marco = -1;

    Paquete paquete;
    crear_paquete(&paquete, OBTENER_MARCO);
    buffer_agregar_uint32(&paquete.payload, jid);
    buffer_agregar_uint32(&paquete.payload, pag);

    enviar_paquete(socket_placa, &paquete);

    liberar_paquete(&paquete);

    Paquete respuesta;
    recibir_paquete(socket_placa, &respuesta);


    if (respuesta.codigo_operacion == RESPUESTA_OBTENER_MARCO) {
        uint32_t resultado = buffer_leer_uint32(&respuesta.payload);
        uint32_t marco_recibido = buffer_leer_uint32(&respuesta.payload);

        if (resultado == MARCO_OK) {
            marco = (int)marco_recibido;
        }
    }

    liberar_paquete(&respuesta);

    return marco;
}

void *solicitar_lectura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio) {
    Paquete paquete;
    crear_paquete(&paquete, LEER_MEMORIA);
    buffer_agregar_uint32(&paquete.payload, jid);
    buffer_agregar_uint32(&paquete.payload, dir_fisica);
    buffer_agregar_uint32(&paquete.payload, tamanio);

    enviar_paquete(socket_placa, &paquete);

    liberar_paquete(&paquete);

    Paquete respuesta;
    recibir_paquete(socket_placa, &respuesta);
    
    void *contenido = NULL;

    if(respuesta.codigo_operacion == RESPUESTA_LEER_MEMORIA) {
        buffer_leer(&respuesta.payload, contenido, tamanio);
    } 

    liberar_paquete(&respuesta);

    return contenido;
}