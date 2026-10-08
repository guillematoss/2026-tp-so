#include "core_instrucciones.h"
#include "core_ejecucion.h"

void op_init_job(t_list *parametros) {
    char *str_path = list_get(parametros, 0);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_INIT_JOB);
    buffer_agregar_string(&paquete.payload, str_path);
    enviar_paquete(socket_plani, &paquete);

    liberar_paquete(&paquete);

    Paquete respuesta;
    recibir_paquete(socket_plani, &respuesta);

    liberar_paquete(&respuesta);
}

void op_sum(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_valor = list_get(parametros, 1);

    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    uint32_t valor = resolver_valor(str_valor);

    *registro = *registro + valor;
}

void op_sub(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_valor = list_get(parametros, 1);

    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    uint32_t valor = resolver_valor(str_valor);

    *registro = *registro - valor;
}

uint32_t resolver_valor(char *str) {
    uint32_t *puntero = obtener_puntero_registro(&registros, str);
    if (puntero != NULL) {
        return *puntero;
    }
    return strtoul(str, NULL, 10);
}

void op_set(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_valor = list_get(parametros, 1);

    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    uint32_t valor = resolver_valor(str_valor);

    *registro = valor;
}

void op_jnz(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_num_instruccion = list_get(parametros, 1);

    uint32_t valor_registro = *obtener_puntero_registro(&registros, str_registro);

    if (valor_registro != 0) {
        uint32_t num_instruccion = strtoul(str_num_instruccion, NULL, 10);
        registros.pc = num_instruccion;
        return;
    }
    registros.pc++;
}

void op_load_batch(t_list *parametros, t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    char *nombre_archivo = list_get(parametros, 0);

    Paquete paquete;
    crear_paquete(&paquete, LOAD_BATCH);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
        buffer_agregar_string(&paquete.payload, nombre_archivo);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_label(t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    Paquete paquete;
    crear_paquete(&paquete, LABEL);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_report(t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    Paquete paquete;
    crear_paquete(&paquete, REPORT);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}



void buffer_agregar_fragmentos(Buffer *buffer, t_list *fragmentos) {
    buffer_agregar_uint32(buffer, list_size(fragmentos));

    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento_fisico *fragmento = list_get(fragmentos, i);
        buffer_agregar_uint32(buffer, fragmento->direccion_fisica);
        buffer_agregar_uint32(buffer, fragmento->tamanio);
    }
}