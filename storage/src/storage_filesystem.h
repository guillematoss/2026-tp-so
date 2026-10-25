#ifndef STORAGE_FILESYSTEM_H_
#define STORAGE_FILESYSTEM_H_

#include "storage_base.h"

#define FIRMA_FILESYSTEM "FAT32_TRAIN"
#define TAM_FIRMA_FILESYSTEM 11
#define TAM_NOMBRE_CHECKPOINT 23
#define TAM_ENTRADA_DIRECTORIO 32

typedef struct {
    char firma[TAM_FIRMA_FILESYSTEM + 1];
    uint32_t tam_bloque;
    uint32_t cant_bloques;
    uint32_t bloques_directorio;
} t_superbloque;

typedef struct {
    uint8_t estado;
    char nombre[TAM_NOMBRE_CHECKPOINT];
    uint32_t tam_checkpoint;
    uint32_t primer_bloque_datos;
} t_entrada_directorio;

uint32_t cantidad_entradas_directorio(void);
bool escribir_entrada_directorio(FILE *archivo, uint32_t indice, const t_entrada_directorio *entrada);
bool leer_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada);
bool escribir_bloque_datos(FILE *archivo, uint32_t nro_bloque, const void *buffer);
bool leer_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer);
uint32_t buscar_bloque_libre_fat(FILE *archivo);
void escribir_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t valor);
bool leer_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t *valor);
bool deserializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada);
bool serializar_entrada_directorio(FILE *archivo, const t_entrada_directorio *entrada);
bool deserializar_superbloque(FILE *archivo, t_superbloque *superbloque);
bool serializar_superbloque(FILE *archivo, const t_superbloque *superbloque);
bool inicializar_filesystem(void);

#endif