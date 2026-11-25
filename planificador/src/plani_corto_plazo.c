#include "plani_corto_plazo.h"
#include "plani_largo_plazo.h"
#include "plani_conexion.h"
#include "plani_algoritmo.h"
#include "plani_quantum.h"
#include "plani_memoria.h"
#include "plani_servicios.h"

//lucas(24/11): a veces se logueaba q otro job entraba a EXEC antes de que este logueara su salida (parecia que habia 2 jobs en EXEC con 1 solo core)
static pthread_mutex_t mutex_devolucion = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    uint32_t jid;
    uint32_t numero_de_pagina;
} t_datos_de_page_fault;

void asignar_job_a_core(t_core_informacion *core, t_job *job) {
    core->job_en_ejecucion = job;
    core->numero_de_despacho++; //lucas(28/10): arranca una rafaga nueva en este core
    cambiar_estado_job(job, ESTADO_EXEC);

    Paquete envio;
    crear_paquete(&envio, ENVIAR_JOB);
    buffer_agregar_uint32(&envio.payload, job->jid);
    buffer_agregar_registros(&envio.payload, &job->contexto);
    enviar_a_core(core, &envio);
    liberar_paquete(&envio);

    arrancar_quantum_si_corresponde(core->id_core, job->jid, core->numero_de_despacho);
}

//~~~~~~~~~~~~~~~~~~~~~+ AUX sobre el manejo de los bloqueos ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//no se si dedicarle su archivo propiop, siento que se va a volver muy verboso 

//lucas(9/9): mandar el job a BLOCK, el que llama se encarga de liberar el core si corresponde
void bloquear_job(t_job *job) {
    cambiar_estado_job(job, ESTADO_BLOCK);
    agregar_a_block(job);
}

//lucas(9/9): si el job ya no esta en BLOCK es que lo finalizaron mientras esperabamos, no hago nada xd
void desbloquear_job_a_ready(uint32_t jid) {
    t_job *job = sacar_de_block(jid);
    if (job == NULL) return;
    cambiar_estado_job(job, ESTADO_READY);
    agregar_a_ready(job);
}

void finalizar_job_bloqueado(uint32_t jid, const char *motivo) {
    t_job *job = sacar_de_block(jid);
    if (job == NULL) return;
    cambiar_estado_job(job, ESTADO_EXIT);
    log_fin_de_job(job, motivo);
    avisar_finalizacion_a_placa(job->jid);
    destruir_job(job);
    sem_post(&sem_replanificar); //lucas(28/10): se libero un lugar en memoria, q el largo plazo deje pasar al siguiennte de NEW
}
//~~~~~~~~~~~~~~~~~~~ PAGE FAULT~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+ ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(9/9): segun pag 11 se debe bloquar job y solicitar a placa carga de pag indicada, una vez cargada, pasa a estad ready

static void *resolver_page_fault(void *argumento) {
    t_datos_de_page_fault *datos = argumento;
    resultado_operacion resultado = pedir_carga_de_pagina(datos->jid, datos->numero_de_pagina);

    if (resultado != RESULTADO_OK) {
        log_error(logger, "(%u) no se pudo cargar la pagina %u: se finaliza el Job", datos->jid, datos->numero_de_pagina);
        finalizar_job_bloqueado(datos->jid, "ERROR_DE_MEMORIA");
    } else {
        desbloquear_job_a_ready(datos->jid);
    }
    free(datos);
    return NULL;
}

static void bloquear_por_page_fault(t_job *job, uint32_t numero_de_pagina) {
    job->estadisticas.cantidad_total_page_faults++;
    bloquear_job(job);

    t_datos_de_page_fault *datos = malloc(sizeof(t_datos_de_page_fault));
    datos->jid = job->jid;
    datos->numero_de_pagina = numero_de_pagina;

    pthread_t hilo;
    pthread_create(&hilo, NULL, resolver_page_fault, datos);
    pthread_detach(hilo);
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

//lucas(4/9): aux para la parte de las syscalls de como tratar la devolucion ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void manejar_devolucion(uint32_t id_core, t_job *job, uint32_t motivo, t_registros *contexto, uint32_t numero_de_pagina) {
    pthread_mutex_lock(&mutex_devolucion);
    t_core_informacion *core = core_por_id(id_core);
    job->contexto = *contexto;//lucas(4/9): IMPORTANTE guardar el contexto actualizaado
    cerrar_rafaga(job);
    if (core != NULL) liberar_core(core);

    switch (motivo) {
    case MOTIVO_EXIT:
    //lucas(28/10): EXIT tmb es una syscall (lo mejnciona pag 19), la logueo y la cuento como las demas
        job->estadisticas.cantidad_total_syscalls++;
        log_info(logger, "## (%u) - Solicitó syscall: EXIT", job->jid);
        cambiar_estado_job(job, ESTADO_EXIT);
        log_fin_de_job(job, "FIN_NORMAL");
        avisar_finalizacion_a_placa(job->jid); //lucas(4/9): en el .h explico
        destruir_job(job);
        sem_post(&sem_replanificar); //lucas(28/10): recien ahora el job salio de memoria, que el largo plazo deje pasar al siguiente de NEW y asii
        break;

    case MOTIVO_FIN_QUANTUM:
        log_info(logger, "## (%u) - Desalojado por fin de quantum", job->jid);
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
        break;

    case MOTIVO_PAGE_FAULT:
        bloquear_por_page_fault(job, numero_de_pagina);
        break;

    //lucas(18/10): pag 11, el contexto ya lo guarde arriba, lo paso a BLOCK y
    //RECIEN AHI le doy la peticion al Servicio (si lo hago antes, el Servicio podria terminar antes de que el job este en BLOCK y quedaria bloqueado para siempre xd)
    case MOTIVO_SYSCALL_BLOQUEANTE:
        bloquear_job(job);
        if (core != NULL) despachar_peticion_pendiente(core);
        break;

    default:
        log_warning(logger, "Motivo de devolucion desconocido: %u", motivo);
        cambiar_estado_job(job, ESTADO_READY);
        agregar_a_ready(job);
        break;
    }
    pthread_mutex_unlock(&mutex_devolucion);
}

//~~~~~~~~~~~~~~~~~~~ el hilo ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

static void planificar_corto_plazo(void) {
    pthread_mutex_lock(&mutex_devolucion); //lucas(24/11): espero a que termine cualquier devolucion que este en curso
    while (1) {
        t_core_informacion *core = algun_core_libre();
        if (core == NULL) break;
        t_job *job = elegir_y_sacar_de_ready();
        if (job == NULL) break;
        asignar_job_a_core(core, job);
    }
    pthread_mutex_unlock(&mutex_devolucion);
}

static void *correr_planificador(void *argumentos) {
    (void)argumentos; //lucas(4/9): me tiraba warning
    while (1) {
        sem_wait(&sem_replanificar);
        planificar_largo_plazo();
        planificar_corto_plazo();
    }
    return NULL;
}

void iniciar_hilo_planificador(void) {
    pthread_t hilo_planificacion;
    pthread_create(&hilo_planificacion, NULL, correr_planificador, NULL);
    pthread_detach(hilo_planificacion);
}