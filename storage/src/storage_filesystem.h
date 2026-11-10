#ifndef STORAGE_FILESYSTEM_H_
#define STORAGE_FILESYSTEM_H_

#include "storage_journal.h"

#define FIRMA_FILESYSTEM "FAT32_TRAIN"
#define TAM_FIRMA_FILESYSTEM 11
#define TAM_ENTRADA_DIRECTORIO 32

#define VALOR_BLOQUE_LIBRE 0x00000000
#define VALOR_BLOQUE_RESERVADO 0x0FFFFFFE
#define VALOR_FIN_CHECKPOINT 0x0FFFFFFF
#define MASCARA_FAT 0x0FFFFFFF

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

bool inicializar_filesystem(void);
bool inicializar_journal(void);

bool serializar_superbloque(FILE *archivo, t_superbloque *superbloque);
bool deserializar_superbloque(FILE *archivo, t_superbloque *superbloque);
bool serializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada);
bool deserializar_entrada_directorio(FILE *archivo, t_entrada_directorio *entrada);

bool leer_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t *valor);
void escribir_entrada_fat(FILE *archivo, uint32_t nro_entrada, uint32_t valor);
uint32_t buscar_bloque_libre_fat(FILE *archivo);

bool leer_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer);
bool escribir_bloque_datos(FILE *archivo, uint32_t nro_bloque, void *buffer);

bool leer_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada);
bool escribir_entrada_directorio(FILE *archivo, uint32_t indice, t_entrada_directorio *entrada);
uint32_t cantidad_entradas_directorio(void);

bool buscar_checkpoint(const char *nombre, uint32_t *indice, t_entrada_directorio *entrada);
bool buscar_entrada_libre(uint32_t *indice);

resultado_operacion storage_guardar_checkpoint(const char *nombre, const void *datos, uint32_t tamanio);
resultado_operacion storage_cargar_checkpoint(const char *nombre, void **datos, uint32_t *tamanio);
resultado_operacion storage_eliminar_checkpoint(const char *nombre);

#endif