#include "placa_atencion.h"

static void atender_planificador(int socket_planificador);
static void atender_core(int socket_core);
static void despachar_operacion(int socket, Paquete *paquete, const char *origen);

void *atender_conexion(void *arg) {
    int socket_cliente = *(int *)arg;
    
    // me falta completar 

    liberar_conexion(socket_cliente);
    return NULL;
}