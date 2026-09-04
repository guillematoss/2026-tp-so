#include "plani_cola.h"
#include "plani_algoritmo.h"

t_queue *cola_new = NULL;
t_list *cola_ready = NULL;
t_list *cola_block = NULL;

pthread_mutex_t mutex_cola_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola_block = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_replanificar;

void inicializar_colas(void) {
    cola_new = queue_create();
    cola_ready = list_create();
    cola_block = list_create();
    sem_init(&sem_replanificar, 0, 0);
}
//lucas(1/9): aca en adelante empiezo a agregar mutex
//funciones basicas para el manejo de los estados como agregar, sacar, buscar... enfocado
//para la planificacion de largo y corto plazo 
void agregar_a_new(t_job *job) {
    pthread_mutex_lock(&mutex_cola_new);
    queue_push(cola_new, job);
    pthread_mutex_unlock(&mutex_cola_new);
    sem_post(&sem_replanificar); //lucas(2/9): sem_wait le aplicare a la hora de correr la planificacion de largo y corto plazo
}

t_job *sacar_primero_de_new(void) {
    pthread_mutex_lock(&mutex_cola_new);
    t_job *job = queue_is_empty(cola_new) ? NULL : queue_pop(cola_new); //lucas(2/9): es otra forma de representarlo
    pthread_mutex_unlock(&mutex_cola_new);
    return job;
}

void agregar_a_ready(t_job *job) {
    pthread_mutex_lock(&mutex_cola_ready);
    list_add(cola_ready, job);
    pthread_mutex_unlock(&mutex_cola_ready);
    sem_post(&sem_replanificar);
}

t_job *elegir_y_sacar_de_ready(void) {
    pthread_mutex_lock(&mutex_cola_ready);
    t_job *job_elegido = elegir_job_de_ready(cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);
    return job_elegido;
}

void agregar_a_block(t_job *job) {
    pthread_mutex_lock(&mutex_cola_block);
    list_add(cola_block, job);
    pthread_mutex_unlock(&mutex_cola_block);
}

static uint32_t jid_buscado = 0;

static bool coincide_el_jid_buscado(void *elemento) { //lucas(2/9): auxiliar de busqueda
    t_job *job = (t_job *)elemento;
    return job->jid == jid_buscado;
}

//lucas(2/9): repito logica + uso funcion auxiliar
t_job *sacar_de_block(uint32_t jid) {
    pthread_mutex_lock(&mutex_cola_block);
    jid_buscado = jid;
    t_job *job = list_remove_by_condition(cola_block, coincide_el_jid_buscado);
    pthread_mutex_unlock(&mutex_cola_block);
    return job;
}

t_job *buscar_en_block(uint32_t jid) {
    pthread_mutex_lock(&mutex_cola_block);
    jid_buscado = jid;
    t_job *job = list_find(cola_block, coincide_el_jid_buscado);
    pthread_mutex_unlock(&mutex_cola_block);
    return job;
}

//lucas(2/9): repito logica
uint32_t cantidad_en_new(void) {
    pthread_mutex_lock(&mutex_cola_new);
    uint32_t total = queue_size(cola_new);
    pthread_mutex_unlock(&mutex_cola_new);
    return total;
}

//lucas(2/9): pensado para controlar el grado de multiprogramacion
//para ello debo de llevar la cuenta por eso el contador
uint32_t cantidad_en_ready(void) { 
    pthread_mutex_lock(&mutex_cola_ready);
    uint32_t total = list_size(cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);
    return total;
}

uint32_t cantidad_en_block(void) {
    pthread_mutex_lock(&mutex_cola_block);
    uint32_t total = list_size(cola_block);
    pthread_mutex_unlock(&mutex_cola_block);
    return total;
}