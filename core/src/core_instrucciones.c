#include "core_instrucciones.h"
#include "core_base.h"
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

    if(RESPUESTA_CREAR_JOB) {
        registros.pc++;
    }

    liberar_paquete(&respuesta);
}

void op_sum(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_valor = list_get(parametros, 1);

    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    uint32_t valor = resolver_valor(str_valor);

    *registro = *registro + valor;

    registros.pc++;
}

void op_sub(t_list *parametros) {
    char *str_registro = list_get(parametros, 0);
    char *str_valor = list_get(parametros, 1);

    uint32_t *registro = obtener_puntero_registro(&registros, str_registro);

    uint32_t valor = resolver_valor(str_valor);

    *registro = *registro - valor;

    registros.pc++;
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

    registros.pc++;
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