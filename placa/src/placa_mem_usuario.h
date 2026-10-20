#ifndef PLACA_MEM_USUARIO_H_
#define PLACA_MEM_USUARIO_H_

#include "placa_base.h"

typedef struct {
    uint32_t marcos_totales;
    uint32_t marcos_libres;
    uint32_t marcos_lockeados;
    uint32_t cantidad_jobs;
} t_stats_memoria;

void memoria_usuario_inicializar(void); //antes de acptar conexiones
void memoria_usuario_destruir(void);
bool memoria_usuario_crear_job(uint32_t jid);

resultado_operacion memoria_usuario_asignar_espacio(uint32_t jid, uint32_t tamanio, uint32_t *direccion_logica_resultado);
resultado_operacion memoria_usuario_liberar_espacio(uint32_t jid, uint32_t direccion_logica, uint32_t *bytes_liberados);

/*
devuelve MARCO_OK y en *marco_resultado el número de marco, si la página está residente (y la deja LOCKEADA)
devuelve MARCO_PAGE_FAULT si no esta residente (no toca *marco_resultado)   */
resultado_marco memoria_usuario_obtener_marco(uint32_t jid, uint32_t nro_pagina, uint32_t *marco_resultado);

// Getter solo lectura, para el que necesite saber TAM_PAGINA
uint32_t memoria_usuario_obtener_tam_pagina(void);

void memoria_usuario_finalizar_job(uint32_t jid);

/* trae la pag del Offload a un marco:
RESULTADO_OK -> quedó cargada
RESULTADO_NO_EXISTE -> el Job/página no existe
RESULTADO_ERROR -> no hay marcos libres ni reemplazables    */
resultado_operacion memoria_usuario_cargar_pagina(uint32_t jid, uint32_t nro_pagina);

void memoria_usuario_deslockear(uint32_t jid);

void memoria_usuario_obtener_stats(t_stats_memoria *stats);

// recorre los jobs y llama a callback una vez por cada uno
void memoria_usuario_listar_jobs(void (*callback)(uint32_t jid, uint32_t paginas_residentes, uint32_t paginas_totales));

resultado_operacion memoria_usuario_leer(uint32_t jid, uint32_t direccion_fisica, uint32_t  tamanio, void *destino);

resultado_operacion memoria_usuario_escribir(uint32_t jid, uint32_t direccion_fisica, uint32_t  tamanio, const void *contenido);

#endif