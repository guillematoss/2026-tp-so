#include "core_instrucciones.h"
#include "core_ejecucion.h"
#include "core_placa.h"

void op_init_job(t_list *parametros) {
    char *str_path = list_get(parametros, 0);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_INIT_JOB);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_string(&paquete.payload, str_path);
    enviar_paquete(socket_plani, &paquete);

    liberar_paquete(&paquete);

    Paquete respuesta;
    if (recibir_paquete(socket_plani, &respuesta) <= 0) {  
        return;
    }
    
    uint32_t resultado = buffer_leer_uint32(&respuesta.payload);
    if (resultado != RESULTADO_OK) {
        log_error(logger, "## JID: %u - INIT_JOB falló", jid_actual);
    } else {
        buffer_leer_uint32(&respuesta.payload);
    }
    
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
    crear_paquete(&paquete, SYSCALL_LOAD_BATCH);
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
    crear_paquete(&paquete, SYSCALL_LABEL);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_report(t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_REPORT);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_forward(t_list *parametros, t_traduccion_instruccion *traduccion) {
    char *str_acumulador = list_get(parametros, 3);
    uint32_t *reg_acumulador = obtener_puntero_registro(&registros, str_acumulador);

    *reg_acumulador = *reg_acumulador + registros.e1 * registros.e2;

    registros.e3 = *reg_acumulador;

    escribir_valor_en_placa(jid_actual, traduccion->direcciones[2]->fragmentos, (uint8_t *)&registros.e3);
}

void op_backward(t_list *parametros, t_traduccion_instruccion *traduccion) {
    char *str_acumulador = list_get(parametros, 3);
    uint32_t *reg_acumulador = obtener_puntero_registro(&registros, str_acumulador);

    *reg_acumulador = *reg_acumulador - registros.e1 * registros.e2;

    registros.e3 = *reg_acumulador;

    escribir_valor_en_placa(jid_actual, traduccion->direcciones[2]->fragmentos, (uint8_t *)&registros.e3);
}

void op_update(t_list *parametros, t_traduccion_instruccion *traduccion) {
    registros.e2 = (registros.e2 + registros.e1) / 2;
    registros.e3 = registros.e3 - registros.e2;

    escribir_valor_en_placa(jid_actual, traduccion->direcciones[1]->fragmentos, (uint8_t *)&registros.e2);
    escribir_valor_en_placa(jid_actual, traduccion->direcciones[2]->fragmentos, (uint8_t *)&registros.e3);
}

void op_alloc(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    char *str_tamanio = list_get(parametros, 1);
    uint32_t tamanio = resolver_valor(str_tamanio);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_ALLOC);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_uint32(&paquete.payload, tamanio);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    Paquete respuesta;
    esperar_paquete(&respuesta, RESPUESTA_ALLOC, socket_plani);

    if(buffer_leer_uint32(&respuesta.payload) == RESULTADO_OK) {
       *registro = buffer_leer_uint32(&respuesta.payload);
    } else {

    }

    liberar_paquete(&respuesta);
}

void op_free(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    uint32_t direccion_logica = resolver_valor(str_registro);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_FREE);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_uint32(&paquete.payload, direccion_logica);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    Paquete respuesta;
    esperar_paquete(&respuesta, RESPUESTA_FREE, socket_plani);
    liberar_paquete(&respuesta);
}

void op_save_checkpoint(t_list *parametros, t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    char *nombre = list_get(parametros, 0);
    char *str_tam = list_get(parametros, 2);

    uint32_t tamanio = resolver_valor(str_tam);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_SAVE_CHECKPOINT);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_string(&paquete.payload, nombre);
    buffer_agregar_uint32(&paquete.payload, tamanio);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_load_checkpoint(t_list *parametros, t_traduccion_instruccion *traduccion, t_estado_ejecucion *estado) {
    char *nombre = list_get(parametros, 0);
    char *str_tam = list_get(parametros, 2);

    uint32_t tamanio = resolver_valor(str_tam);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_LOAD_CHECKPOINT);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_string(&paquete.payload, nombre);
    buffer_agregar_uint32(&paquete.payload, tamanio);
    buffer_agregar_fragmentos(&paquete.payload, traduccion->direcciones[0]->fragmentos);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}

void op_delete_checkpoint(t_list *parametros, t_estado_ejecucion *estado) {
    char *nombre = list_get(parametros, 0);

    Paquete paquete;
    crear_paquete(&paquete, SYSCALL_DELETE_CHECKPOINT);
    buffer_agregar_uint32(&paquete.payload, jid_actual);
    buffer_agregar_string(&paquete.payload, nombre);

    enviar_paquete(socket_plani, &paquete);
    liberar_paquete(&paquete);

    estado->job_ejecutando = false;
    estado->motivo = MOTIVO_SYSCALL_BLOQUEANTE;
}