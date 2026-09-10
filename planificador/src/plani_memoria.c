#include "plani_memoria.h"
#include "plani_conexion.h"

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