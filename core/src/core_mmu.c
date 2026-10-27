#include "core_mmu.h"
#include "core_ejecucion.h"
#include "core_placa.h"

t_traduccion_instruccion *validar_y_ejecutar_mmu(t_instruccion *instruccion, t_estado_ejecucion *estado) {
    t_op op = instruccion->operacion;

    if(!op_requiere_mmu(op)) {
    return NULL;
    }

    if(op == OP_FORWARD || op == OP_BACKWARD || op == OP_UPDATE) {
      return traducir_direcciones(instruccion, estado);
    }

    return traducir_direccion_syscall(instruccion, estado);

}

static void liberar_direccion_traducida(t_direccion_traducida *dt) {
    if (dt == NULL) return;
    //liberar_paginas_lockeadas(dt->fragmentos);
    list_destroy_and_destroy_elements(dt->fragmentos, free);
    free(dt);
}

void liberar_traduccion(t_traduccion_instruccion *traduccion) {
    if (traduccion == NULL) {
        return;
    }

    for (int i = 0; i < 3; i++) {
        if (traduccion->direcciones[i] != NULL) {
            liberar_direccion_traducida(traduccion->direcciones[i]);
        }
    }

    free(traduccion);
}

t_traduccion_instruccion *traducir_direcciones(t_instruccion *instruccion, t_estado_ejecucion *estado) {

    t_traduccion_instruccion *traduccion = calloc(1, sizeof(t_traduccion_instruccion));

    for (int i = 0; i < 3; i++) {
        char *nombre_registro = list_get(instruccion->parametros, i);
        uint32_t direccion_logica = *obtener_puntero_registro(&registros, nombre_registro);

        t_list *fragmentos = traducir_rango(direccion_logica, sizeof(uint32_t), estado);

        for (int i = 0; i < 3; i++) {
            char *nombre_registro = list_get(instruccion->parametros, i);
            uint32_t direccion_logica = *obtener_puntero_registro(&registros, nombre_registro);

            t_list *fragmentos = traducir_rango(direccion_logica, sizeof(uint32_t), estado);

            if (!estado->job_ejecutando) {
                liberar_traduccion(traduccion);
                return NULL;
            }

            t_direccion_traducida *direccion_traducida = malloc(sizeof(t_direccion_traducida));
            direccion_traducida->fragmentos = fragmentos;
            traduccion->direcciones[i] = direccion_traducida;
        }

        t_direccion_traducida *direccion_traducida = malloc(sizeof(t_direccion_traducida));
        direccion_traducida->fragmentos = fragmentos;
        traduccion->direcciones[i] = direccion_traducida;

        if (!estado->job_ejecutando) {
            liberar_traduccion(traduccion);
            return NULL;
        }

    }

    return traduccion;
}

t_traduccion_instruccion *traducir_direccion_syscall(t_instruccion *instruccion, t_estado_ejecucion *estado) {
    int indice_direccion;
    int indice_tamanio;

    switch (instruccion->operacion) {
        case OP_LOAD_BATCH:
            indice_direccion = 1;
            indice_tamanio = 2;
            break;
        case OP_LABEL:
        case OP_REPORT:
            indice_direccion = 0;
            indice_tamanio = 1;
            break;
        case OP_SAVE_CHECKPOINT:
        case OP_LOAD_CHECKPOINT:
            indice_direccion = 1;
            indice_tamanio = 2;
            break;
        default:
            return NULL;
    }

    char *nombre_registro_direccion = list_get(instruccion->parametros, indice_direccion);
    char *nombre_registro_tamanio = list_get(instruccion->parametros, indice_tamanio);

    uint32_t direccion_logica = *obtener_puntero_registro(&registros, nombre_registro_direccion);
    uint32_t tamanio = *obtener_puntero_registro(&registros, nombre_registro_tamanio);

    t_list *fragmentos = traducir_rango(direccion_logica, tamanio, estado);

    if (!estado->job_ejecutando) {
        return NULL;
    }

    t_traduccion_instruccion *traduccion = malloc(sizeof(t_traduccion_instruccion));
    for (int i = 0; i < 3; i++) {
        traduccion->direcciones[i] = NULL;
    }

    t_direccion_traducida *direccion_traducida = malloc(sizeof(t_direccion_traducida));
    direccion_traducida->fragmentos = fragmentos;
    traduccion->direcciones[0] = direccion_traducida;

    return traduccion;
}

t_list *traducir_rango(uint32_t direccion_logica, uint32_t tamanio, t_estado_ejecucion *estado) {
    t_list *fragmentos = list_create();

    uint32_t bytes_restantes = tamanio;
    uint32_t direccion_actual = direccion_logica;

    while (bytes_restantes > 0) {
        uint32_t nro_pagina = direccion_actual / tam_pagina;
        uint32_t desplazamiento = direccion_actual % tam_pagina;

        int marco = solicitar_marco(jid_actual, nro_pagina);
        if (marco == -1) {
            log_info(logger, "## JID: %u - Page Fault - Página: %u", jid_actual, nro_pagina);
            estado->job_ejecutando = false;
            estado->motivo = MOTIVO_PAGE_FAULT;
            pag_page_fault = nro_pagina;
            list_destroy_and_destroy_elements(fragmentos, free);
            return NULL;
        } else {
            pags_lockeadas = true;
        }

        uint32_t espacio_en_pagina = tam_pagina - desplazamiento;
        uint32_t bytes_en_este_fragmento;

        if (bytes_restantes < espacio_en_pagina) {
            bytes_en_este_fragmento = bytes_restantes;
        } else {
            bytes_en_este_fragmento = espacio_en_pagina;
        }

        t_fragmento_fisico *fragmento = malloc(sizeof(t_fragmento_fisico));
        fragmento->direccion_fisica = (marco * tam_pagina) + desplazamiento;
        fragmento->tamanio = bytes_en_este_fragmento;
        list_add(fragmentos, fragmento);

        direccion_actual += bytes_en_este_fragmento;
        bytes_restantes -= bytes_en_este_fragmento;
    }

    return fragmentos;
}

void cargar_registros_entrenamiento(t_instruccion *instruccion, t_traduccion_instruccion *traduccion) {
    switch (instruccion->operacion) {
        case OP_FORWARD:
        case OP_BACKWARD:
            registros.e1 = leer_valor_de_placa(traduccion->direcciones[0]->fragmentos);
            registros.e2 = leer_valor_de_placa(traduccion->direcciones[1]->fragmentos);
            break;

        case OP_UPDATE:
            registros.e1 = leer_valor_de_placa(traduccion->direcciones[0]->fragmentos);
            registros.e2 = leer_valor_de_placa(traduccion->direcciones[1]->fragmentos);
            registros.e3 = leer_valor_de_placa(traduccion->direcciones[2]->fragmentos);
            break;

        default:
            break;
    }
}

bool op_requiere_mmu(t_op operacion) {
    switch (operacion) {
        case OP_FORWARD:
        case OP_BACKWARD:
        case OP_UPDATE:
        case OP_LOAD_BATCH:
        case OP_LABEL:
        case OP_REPORT:
        case OP_SAVE_CHECKPOINT:
        case OP_LOAD_CHECKPOINT:
            return true;
        default:
            return false;
    }
}