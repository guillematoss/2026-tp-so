#include "plani_storage.h"

//lucas(15/10): mismo patron que consultar_a_placa, osea varios hilos le pueden hablar al storage a la vez (un hilo por checkpoint), 
//asi que pedido+respuesta van juntos bajo el mutex
static pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;

static bool consultar_a_storage(Paquete *pedido, Paquete *respuesta) {
    pthread_mutex_lock(&mutex_storage);
    enviar_paquete(socket_storage, pedido);
    bool llego = recibir_paquete(socket_storage, respuesta);
    pthread_mutex_unlock(&mutex_storage);
    if (!llego) {
        log_error(logger, "Se perdio la conexion con el STORAGE");
    }
    liberar_paquete(pedido);
    return llego;
}

//lucas(15/10):pag 28 cita: "Guardar un Checkpoint: se recibira el nombre junto con el contenido a persistir"
resultado_operacion pedir_guardado_de_checkpoint(const char *nombre, const void *datos, uint32_t tamanio) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, GUARDAR_CHECKPOINT);
    buffer_agregar_string(&pedido.payload, nombre);
    buffer_agregar_uint32(&pedido.payload, tamanio);
    buffer_agregar(&pedido.payload, datos, tamanio);
    if (!consultar_a_storage(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        return RESULTADO_ERROR;
    }
    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado;
}

//lucas(16/10): pag28 "cargar un checkpoint: se recibira el nombre y se debera responder su contenido completo"
void *pedir_carga_de_checkpoint(const char *nombre, uint32_t *tamanio, resultado_operacion *resultado) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, CARGAR_CHECKPOINT);
    buffer_agregar_string(&pedido.payload, nombre);
    *tamanio = 0;
    if (!consultar_a_storage(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        *resultado = RESULTADO_ERROR;
        return NULL;
    }
    *resultado = buffer_leer_uint32(&respuesta.payload);
    if (*resultado != RESULTADO_OK) {
        liberar_paquete(&respuesta);
        return NULL;
    }
    *tamanio = buffer_leer_uint32(&respuesta.payload);
    void *datos = malloc(*tamanio);
    buffer_leer(&respuesta.payload, datos, *tamanio);
    liberar_paquete(&respuesta);
    return datos;
}

//lucas(16/10):pag 28 "eliminar un ccheckpoint: se recibira el nombre y se debera liberar el espacio que ocupaba"
resultado_operacion pedir_eliminacion_de_checkpoint(const char *nombre) {
    Paquete pedido, respuesta;
    crear_paquete(&pedido, ELIMINAR_CHECKPOINT);
    buffer_agregar_string(&pedido.payload, nombre);
    if (!consultar_a_storage(&pedido, &respuesta)) {
        liberar_paquete(&respuesta);
        return RESULTADO_ERROR;
    }
    resultado_operacion resultado = buffer_leer_uint32(&respuesta.payload);
    liberar_paquete(&respuesta);
    return resultado;
}