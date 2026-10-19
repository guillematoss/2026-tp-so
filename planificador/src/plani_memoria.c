#include "plani_memoria.h"
#include "plani_conexion.h"
#include <utils/fragmentos.h>

//lucas(9/9): pag 11, "ALLOC se deriva a la placa", ella decide si hay espacio y me
//devuelve la direccion logica, yo solo soy el intermediario en si o eso entendi, igual en el grupo
//de diagramas les dejare el diagrama de como lo interprete
resultado_operacion pedir_asignacion_de_espacio(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, ASIGNAR_ESPACIO);
    buffer_agregar_uint32(&pedido.payload, jid);
    buffer_agregar_uint32(&pedido.payload, tamanio);
    if (!consultar_a_placa(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        return RESULTADO_ERROR;
    }

    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    *direccion_logica = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado;
}

//lucas(9/9): jaja repito logica
resultado_operacion pedir_liberacion_de_espacio(uint32_t jid, uint32_t direccion_logica, uint32_t *bytes_liberados) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, LIBERAR_ESPACIO);
    buffer_agregar_uint32(&pedido.payload, jid);
    buffer_agregar_uint32(&pedido.payload, direccion_logica);
    if (!consultar_a_placa(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        return RESULTADO_ERROR;
    }

    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    *bytes_liberados = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado;
}

resultado_operacion pedir_carga_de_pagina(uint32_t jid, uint32_t numero_de_pagina) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, CARGAR_PAGINA);
    buffer_agregar_uint32(&pedido.payload, jid);
    buffer_agregar_uint32(&pedido.payload, numero_de_pagina);
    if (!consultar_a_placa(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        return RESULTADO_ERROR;
    }

    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado;
}

void *solicitar_lectura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio) {

    void *contenido = NULL;

    Paquete paquete;
    crear_paquete(&paquete, LEER_MEMORIA);
    buffer_agregar_uint32(&paquete.payload, jid);
    buffer_agregar_uint32(&paquete.payload, dir_fisica);
    buffer_agregar_uint32(&paquete.payload, tamanio);

    Paquete respuesta;

    //lucas(18/10): estaba copiaando sobre un puntero NULL, asi que lo cambio para reservar primero los bytres
    if (consultar_a_placa(&paquete, &respuesta) && respuesta.codigo_operacion == RESPUESTA_LEER_MEMORIA) {
        contenido = malloc(tamanio);
        buffer_leer(&respuesta.payload, contenido, tamanio);
    }
    
    liberar_paquete(&respuesta);
    return contenido;
}

uint8_t *leer_bytes_de_placa(uint32_t jid, t_list *fragmentos, uint32_t tamanio_total) {
    uint8_t *buffer = malloc(tamanio_total);
    uint32_t offset = 0;

    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento_fisico *fragmento = list_get(fragmentos, i);

        void *contenido = solicitar_lectura(jid, fragmento->direccion_fisica, fragmento->tamanio);
        if (contenido == NULL) {//lucas(18/10): la placa no respondio bien, no sigo
            free(buffer);
            return NULL;
        }
        log_info(logger, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u",
                 jid, fragmento->direccion_fisica, fragmento->tamanio);

        memcpy(buffer + offset, contenido, fragmento->tamanio);
        offset += fragmento->tamanio;
        free(contenido);
    }

    return buffer;
}

void solicitar_escritura(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, uint8_t *datos) {
    Paquete paquete;
    crear_paquete(&paquete, ESCRIBIR_MEMORIA);
    buffer_agregar_uint32(&paquete.payload, jid);
    buffer_agregar_uint32(&paquete.payload, dir_fisica);
    buffer_agregar_uint32(&paquete.payload, tamanio);
    
    for (uint32_t i = 0; i < tamanio; i++) {
        buffer_agregar_uint8(&paquete.payload, datos[i]);
    }

    Paquete respuesta;
    consultar_a_placa(&paquete, &respuesta);
    buffer_leer_uint32(&respuesta.payload); //lucas(18/10): leo el [resultado] asi no sale el warning que me tiraba en la terminal xd
    liberar_paquete(&respuesta);
    return;
}

void escribir_bytes_en_placa(uint32_t jid, t_list *fragmentos, uint8_t *datos) {
    uint32_t offset = 0;

    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento_fisico *fragmento = list_get(fragmentos, i);

        solicitar_escritura(jid, fragmento->direccion_fisica, fragmento->tamanio, datos+offset);

        log_info(logger, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u",
                 jid, fragmento->direccion_fisica, fragmento->tamanio);

        offset += fragmento->tamanio;
    }
}