#ifndef STORAGE_FILESYSTEM_H_
#define STORAGE_FILESYSTEM_H_

#include "storage_base.h"

#define FIRMA_FILESYSTEM "FAT32_TRAIN"
#define TAM_FIRMA_FILESYSTEM 11
#define TAM_NOMBRE_CHECKPOINT 23

typedef struct {
    char firma[TAM_FIRMA_FILESYSTEM];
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

bool inicializar_filesystem(void);
bool serializar_superbloque(FILE *archivo, const t_superbloque *superbloque);
bool deserializar_superbloque(FILE *archivo, t_superbloque *superbloque);
bool serializar_entrada_directorio(FILE *archivo, const t_entrada_directorio *entrada);
bool deserializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada);
uint32_t leer_entrada_fat(FILE *archivo, uint32_t nro_entrada);
void escribir_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t valor);
uint32_t buscar_bloque_libre_fat(FILE *archivo);

#endif