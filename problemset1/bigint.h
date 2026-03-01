#ifndef BIGINT_H
#define BIGINT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  int32_t high;
  uint32_t *low_parts;
} BigInt;

BigInt new_bigint(int64_t high, uint32_t *low_parts);
void free_bigint(BigInt *bigint);

uint32_t loword(uint32_t x);
uint32_t hiword(uint32_t x);

void print_bigint_twos_complement(const BigInt *num);

typedef struct {
  uint32_t result;
  uint32_t overflow;
} low_part_sum_result;

low_part_sum_result sum_low_parts(uint32_t a, uint32_t b);

typedef struct {
  union {
    int32_t i32;
    uint32_t u32;
  } result;
  int32_t overflow;
} high_part_sum_result;

high_part_sum_result sum_high_parts(int32_t a, int32_t b);

uint32_t sum_bigint(BigInt *const a, const BigInt *const b);

#endif
