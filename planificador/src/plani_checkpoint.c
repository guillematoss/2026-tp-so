#include "plani_checkpoint.h"
#include "plani_conexion.h"
#include "plani_corto_plazo.h"
#include "plani_memoria.h"
#include "plani_storage.h"

static void destruir_peticion(t_peticion_servicios *peticion) {
    free(peticion->archivo);
    list_destroy_and_destroy_elements(peticion->fragmentos, free);
    free(peticion);
}

//~~~~~~~~~~~~~~~~~~~ SAVE_CHECKPOINT ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//leer memoria del job tal cant de bytes y enviar a storage
// si no hay espoacio, se informa la situiacion a plani y finaluzar JOB
static void *resolver_save(void *argumento) {
    t_peticion_servicios *p = argumento;

    uint8_t *datos = leer_bytes_de_placa(p->jid, p->fragmentos, p->tamanio);
    if (datos == NULL) {
        //lucas(17/10): no se pudo leer la memoria del job, no tengo nada que guardar
        solicitar_deslockeo_de_paginas(p->jid);
        finalizar_job_bloqueado(p->jid, "ERROR_DE_MEMORIA");
        destruir_peticion(p);
        return NULL;
    }

    resultado_operacion resultado = pedir_guardado_de_checkpoint(p->archivo, datos, p->tamanio);
    free(datos);
    solicitar_deslockeo_de_paginas(p->jid);//antes de pasarlo a READY

    if (resultado == RESULTADO_OK) {
        desbloquear_job_a_ready(p->jid);
    } else if (resultado == RESULTADO_SIN_ESPACIO) {
        //lucas(19/10):el storage no tuvo espacio
        finalizar_job_bloqueado(p->jid, "SIN_ESPACIO_EN_STORAGE");
    } else {
        //lucas(25/11): el storage fallo o se cayo en el medio, para evitar que nos tire SIN ESPACIO sinedo que no es asi
        finalizar_job_bloqueado(p->jid, "ERROR_DE_STORAGE");
    }
    destruir_peticion(p);
    return NULL;
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~LOAD_CHECKPOINT ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//solicitar contenido a storage y escribir la cant de bytes en la mem del job
//si no hay, entonces informo dicha situiacion al plani y se finaliza el JOB

static void *resolver_load(void *argumento) {
    t_peticion_servicios *p = argumento;

    uint32_t tamanio_guardado = 0;
    resultado_operacion resultado;
    void *contenido = pedir_carga_de_checkpoint(p->archivo, &tamanio_guardado, &resultado);

    if (resultado == RESULTADO_OK) {
        //lucas(17/10): escribo dicha cantidad (la que pidio el Core), llo del calloc deja todo en 0 por eso
        uint8_t *a_escribir = calloc(1, p->tamanio);

        //lucas(17/10): peeero si el checkpoint guardado es mas chico que lo que pide el core,copio solo lo que hay y el resto queda en 0
        uint32_t bytes_a_copiar = p->tamanio;
        if (tamanio_guardado < p->tamanio) {
            bytes_a_copiar = tamanio_guardado;
        }

        memcpy(a_escribir, contenido, bytes_a_copiar);
        escribir_bytes_en_placa(p->jid, p->fragmentos, a_escribir);
        free(a_escribir);
    }
    free(contenido);
    solicitar_deslockeo_de_paginas(p->jid);

    if (resultado == RESULTADO_OK) {
        desbloquear_job_a_ready(p->jid);
    } else if (resultado == RESULTADO_NO_EXISTE) {
        finalizar_job_bloqueado(p->jid, "CHECKPOINT_INEXISTENTE");
    } else {
        finalizar_job_bloqueado(p->jid, "ERROR_DE_STORAGE");
    }

    destruir_peticion(p);
    return NULL;
}

//~~~~~~~~~~~~~~~~~~~DELETE_CHECKPOINT~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

static void *resolver_delete(void *argumento) {
    t_peticion_servicios *p = argumento;

    resultado_operacion resultado = pedir_eliminacion_de_checkpoint(p->archivo);
    if (resultado != RESULTADO_OK)
        log_warning(logger, "(%u) DELETE_CHECKPOINT: '%s' no existe, el Job sigue", p->jid, p->archivo);

    desbloquear_job_a_ready(p->jid);
    destruir_peticion(p);
    return NULL;
}

//lucas(19/10): cada checkpoint en su propio hilo, asi el hilo que atiende al core no se queda esperando al storage (mismo motivo que el page fault)
void atender_checkpoint(t_peticion_servicios *peticion, op_code tipo) {
    void *(*resolver)(void *) = NULL;
    switch (tipo) {
        case SYSCALL_SAVE_CHECKPOINT: resolver = resolver_save;
        break;
        case SYSCALL_LOAD_CHECKPOINT: resolver = resolver_load;
        break;
        case SYSCALL_DELETE_CHECKPOINT: resolver = resolver_delete;
        break;
        
        default:
            log_warning(logger, "Checkpoint desconocido: %d", tipo);
            destruir_peticion(peticion);
            return;
    }
    pthread_t hilo;
    pthread_create(&hilo, NULL, resolver, peticion);
    pthread_detach(hilo);
}