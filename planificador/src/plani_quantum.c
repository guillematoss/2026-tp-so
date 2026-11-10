#include "plani_quantum.h"
#include "plani_algoritmo.h"
#include "plani_conexion.h"

//lucas(3/9): necesiario para la creacion del hilo para saber
//que core estaba corriendo, y que JOB era, por eso lo empaquetamos
typedef struct {
    uint32_t id_core;
    uint32_t jid;
    uint32_t numero_de_despacho; //lucas(29/10): de que rafaga es este quantum
} t_datos_del_quantum;

//lucas(3/9): la funcion que corre en un hilo nuevo
static void *correr_quantum(void *argumento) {
    t_datos_del_quantum *datos = argumento;
    usleep(configuracion.quantum_rr * 1000); //lucas(3/9): practicamente dormimos el hilo, mientras el resto dle planificador sigue ahi normal tranqui

    //lucas(3/9): al despertarse, busco de nuevo el core por id
    //mas q nada por tema de q ya paso tiempo, mientras este hilo dormia, podria haber pasado q:
    //uno, el job pudo haber terminado, pudo haber llamado a una syscall bloquante y liberado el core 
    //o tmb pudo haber entrado otro job en ese mismo core (para evitar desalojar el JOB equipovado en si)
    t_core_informacion *core = core_por_id(datos->id_core);
    //lucas(29/10): ademas del jid comparo el numero de despacho,si el job se bloqueo y volvio a entrar a este mismo core, este quantum es de la rafaga 
    //vieja y no lo tengo que cortar (la nueva tiene su propio hilo)
    if (core != NULL && core->job_en_ejecucion != NULL && core->job_en_ejecucion->jid == datos->jid
        && core->numero_de_despacho == datos->numero_de_despacho) {
        log_debug(logger, "Quantum vencido para el JID %u en el Core %u", datos->jid, datos->id_core);
        enviar_interrupcion_a_core(core);
    }
    free(datos);
    return NULL;
}

//lucas(3/9): CADA que un JOB entra a ejecutar, vamos a lanzar un hilo descartable que va a dormir exactamente el quantum
//y al despertarse, si el JOB todavia sigue ahi, INTERRUMPIRLO
void arrancar_quantum_si_corresponde(uint32_t id_core, uint32_t jid, uint32_t numero_de_despacho) {
    if (algoritmo_actual() != ALGORITMO_RR) return; //lucas(3/9): obvio tiene que ser RR, si no... AFUERA

    t_datos_del_quantum *datos = malloc(sizeof(t_datos_del_quantum));
    datos->id_core = id_core;
    datos->jid = jid;
    datos->numero_de_despacho = numero_de_despacho;

    pthread_t hilo_quantum;
    pthread_create(&hilo_quantum, NULL, correr_quantum, datos); //lucas(3/9): un hilo dedicado a los hilos del quantum
    pthread_detach(hilo_quantum);
}