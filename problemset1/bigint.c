#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define LOWORD_MASK_UINT32_T (1 << (sizeof(uint32_t) << 2)) - 1

typedef struct {
  int32_t high;
  uint32_t *low_parts; // first element is the length of the array, rest is
                       // digits in little endian
} BigInt;

BigInt new_bigint(int64_t high, uint32_t *low_parts) {
  BigInt result;
  result.high = high;
  result.low_parts = low_parts;
  return result;
}

void free_bigint(BigInt *bigint) {
  free(bigint->low_parts);
  bigint->low_parts = NULL;
}

int normalize_bigint(BigInt *const n) {
  if (!n || !n->low_parts) {
    return 1;
  }

  uint32_t len = n->low_parts[0];

  uint32_t sign_ext = (n->high < 0) ? 0xFFFFFFFF : 0x00000000;

  while (len > 1 && n->low_parts[len] == sign_ext &&
         ((n->low_parts[len - 1] >> 31) == (uint32_t)(n->high < 0 ? 1 : 0))) {
    len--;
  }

  if (len == n->low_parts[0]) {
    return 0;
  }

  uint32_t *new_parts = realloc(n->low_parts, (len + 1) * sizeof(uint32_t));
  if (!new_parts) {
    return 1;
  }
  new_parts[0] = len;
  n->low_parts = new_parts;

  return 0;
}

uint32_t loword(uint32_t x) { return x & LOWORD_MASK_UINT32_T; }

uint32_t hiword(uint32_t x) { return x >> (sizeof(uint32_t) << 2); }

static void print_positive_bigint(uint32_t high, const uint32_t *low_parts,
                                  uint32_t length) {
  if (length == 0) {
    printf("%u", high);
    return;
  }
  if (length == 1 && high == 0) {
    printf("%u", low_parts[1]);
    return;
  }
  if (length == 1) {
    uint64_t value = ((uint64_t)high << 32) | low_parts[1];
    printf("%llu", (unsigned long long)value);
    return;
  }

  uint32_t *digits = malloc((length + 1) * sizeof(uint32_t));
  if (!digits) {
    printf("(ошибка памяти)");
    return;
  }
  for (uint32_t i = 0; i < length; i++) {
    digits[i] = low_parts[i + 1];
  }
  uint32_t high_val = high;
  uint32_t active = length;

  char result[4096];
  int result_len = 0;

  while (active > 0 || high_val > 0) {
    uint64_t remainder = 0;

    uint64_t cur = ((uint64_t)0 << 32) | high_val;
    high_val = (uint32_t)(cur / 10);
    remainder = cur % 10;

    for (int i = (int)active - 1; i >= 0; i--) {
      cur = (remainder << 32) | digits[i];
      digits[i] = (uint32_t)(cur / 10);
      remainder = cur % 10;
    }

    result[result_len++] = (char)('0' + remainder);

    while (active > 0 && digits[active - 1] == 0) {
      active--;
    }
  }

  if (result_len == 0) {
    putchar('0');
  } else {
    for (int i = result_len - 1; i >= 0; i--) {
      putchar(result[i]);
    }
  }

  free(digits);
}

void print_bigint(const BigInt *num) {
  if (!num || !num->low_parts) {
    printf("0\n");
    return;
  }

  uint32_t length = num->low_parts[0];
  bool is_negative = (num->high & 0x80000000) != 0;

  if (!is_negative) {
    print_positive_bigint(num->high, num->low_parts, length);
    putchar('\n');
    return;
  }

  uint32_t *temp = malloc((length + 1) * sizeof(uint32_t));
  if (!temp) {
    printf("(ошибка памяти)\n");
    return;
  }

  for (uint32_t i = 0; i <= length; i++) {
    temp[i] = num->low_parts[i];
  }
  uint32_t temp_high = (uint32_t)num->high;

  for (uint32_t i = 1; i <= length; i++) {
    temp[i] = ~temp[i];
  }
  temp_high = ~temp_high;

  uint64_t carry = 1;
  for (uint32_t i = 1; i <= length; i++) {
    uint64_t sum = (uint64_t)temp[i] + carry;
    temp[i] = (uint32_t)sum;
    carry = sum >> 32;
  }
  if (carry) {
    temp_high = (uint32_t)((uint64_t)temp_high + carry);
  }

  printf("-");
  print_positive_bigint(temp_high, temp, length);
  putchar('\n');

  free(temp);
}
typedef struct {
  union {
    int32_t i32;
    uint32_t u32;
  } result;
  union {
    int32_t i32;
    uint32_t u32;
  } overflow;
} overflowed_uint32_t;

overflowed_uint32_t sum_low_parts(uint32_t a, uint32_t b) {
  overflowed_uint32_t result;
  uint64_t sum = (uint64_t)a + (uint64_t)b;
  result.result.u32 = sum;
  result.overflow.u32 = sum >> 32;

  return result;
}

overflowed_uint32_t sum_high_parts(int32_t a, int32_t b) {
  overflowed_uint32_t result;
  int64_t sum = (int64_t)a + (int64_t)b;
  result.result.i32 = sum & UINT32_MAX;
  result.overflow.i32 = (sum >> 32) & UINT32_MAX;

  return result;
}

uint32_t sum_bigint(BigInt *const a, const BigInt *const b) {
  if (!a || !b) {
    return 1;
  }

  if (a->low_parts[0] < b->low_parts[0]) {
    a->low_parts[0] = b->low_parts[0];
    a->low_parts = (uint32_t *)realloc(a->low_parts, sizeof(uint32_t) *
                                                         (a->low_parts[0] + 1));

    if (!a->low_parts)
      return 1;
  }

  uint32_t i, carry = 0;
  for (i = 1; i <= a->low_parts[0]; i++) {
    overflowed_uint32_t result =
        sum_low_parts(a->low_parts[i], b->low_parts[i]);
    a->low_parts[i] = result.result.u32 + carry;
    carry = result.overflow.u32;
  }

  overflowed_uint32_t result = sum_high_parts(a->high, b->high);
  if (result.overflow.u32) {
    a->low_parts[0] = a->low_parts[0] + 1;
    a->low_parts = (uint32_t *)realloc(a->low_parts, sizeof(uint32_t) *
                                                         (a->low_parts[0] + 1));
    if (!a->low_parts) {
      return 1;
    }
    a->low_parts[a->low_parts[0]] = result.result.u32;
    a->high = result.overflow.i32;
  } else {
    a->high = result.result.i32;
  }

  return 0;
}

static void sub_shifted(BigInt *result, const BigInt *val,
                        uint32_t shift_limbs) {
  int64_t borrow = 0;
  uint32_t result_len = result->low_parts[0];
  uint32_t val_len = val->low_parts[0];

  for (uint32_t i = 1; i <= result_len + 1; i++) {
    uint32_t val_idx = i - shift_limbs;

    int64_t r_part, v_part;

    if (i <= result_len)
      r_part = (int64_t)(uint64_t)result->low_parts[i];
    else
      r_part = (int64_t)(int32_t)result->high;

    if (val_idx < 1 || val_idx > val_len + 1)
      v_part = 0;
    else if (val_idx <= val_len)
      v_part = (int64_t)(uint64_t)val->low_parts[val_idx];
    else
      v_part = (int64_t)(int32_t)val->high;

    int64_t diff = r_part - v_part + borrow;
    borrow = diff >> 32;

    if (i <= result_len)
      result->low_parts[i] = (uint32_t)diff;
    else
      result->high = (int32_t)diff;
  }
}

int mul_bigint(const BigInt *const a, const BigInt *const b,
               BigInt *const result) {
  if (!a || !b) {
    return 1;
  }
  if (result->low_parts != NULL) {
    free(result->low_parts);
    result->low_parts = NULL;
  }

  uint32_t a_len = a->low_parts[0];
  uint32_t b_len = b->low_parts[0];

  uint32_t result_len = a_len + b_len + 2;
  uint32_t *result_parts = calloc(result_len + 1, sizeof(uint32_t));
  if (!result_parts) {
    return 1;
  }
  result_parts[0] = result_len;
  result->high = 0;
  result->low_parts = result_parts;

  uint32_t carry = 0;
  for (uint32_t i = 1; i <= a_len + 1; i++) {
    carry = 0;
    uint64_t a_part;
    if (i <= a_len)
      a_part = (uint64_t)a->low_parts[i];
    else
      a_part = (uint64_t)(uint32_t)a->high;

    for (uint32_t j = 1; j <= b_len + 1; j++) {
      uint64_t b_part;
      if (j <= b_len)
        b_part = (uint64_t)b->low_parts[j];
      else
        b_part = (uint64_t)(uint32_t)b->high;

      uint64_t product = a_part * b_part;
      uint64_t sum = (uint64_t)result->low_parts[i + j - 1] + product + carry;
      result->low_parts[i + j - 1] = (uint32_t)sum;
      carry = sum >> 32;
    }

    uint32_t pos = i + b_len + 1;
    if (pos > result_len)
      result->high += (int32_t)carry;
    else {
      uint64_t sum = (uint64_t)result->low_parts[pos] + carry;
      result->low_parts[pos] = (uint32_t)sum;
      uint32_t c2 = (uint32_t)(sum >> 32);
      for (uint32_t k = pos + 1; c2 && k <= result_len; k++) {
        uint64_t s = (uint64_t)result->low_parts[k] + c2;
        result->low_parts[k] = (uint32_t)s;
        c2 = (uint32_t)(s >> 32);
      }
      if (c2)
        result->high += (int32_t)c2;
    }
  }

  if (a->high < 0) {
    sub_shifted(result, b, a_len + 1);
  }
  if (b->high < 0) {
    sub_shifted(result, a, b_len + 1);
  }

  normalize_bigint(result);

  return 0;
}
void print_bits(uint32_t x) {
  for (int i = 31; i >= 0; i--) {
    printf("%u", (x >> i) & 1);
  }
  putchar('\n');
}

void print_bits_bigint(const BigInt *const bigint) {
  if (!bigint) {
    printf("0\n");
    return;
  }

  uint32_t length = bigint->low_parts[0];
  union {
    int32_t i32;
    uint32_t u32;
  } high;
  high.i32 = bigint->high;

  print_bits(high.u32);

  for (uint32_t i = length; i > 0; i--) {
    print_bits(bigint->low_parts[i]);
  }
}

int main() {
  uint32_t *low_parts_a = (uint32_t *)malloc(sizeof(uint32_t) * 2);
  low_parts_a[0] = 1;
  low_parts_a[1] = 0b00010101010000110100000000000000;

  uint32_t *low_parts_b = (uint32_t *)malloc(sizeof(uint32_t) * 2);
  low_parts_b[0] = 1;
  low_parts_b[1] = 0b10110001001110110000001111100100;

  BigInt a = new_bigint(0b11111111110101000100110100110111, low_parts_a);
  BigInt b = new_bigint(0b00000000000000000001111101110101, low_parts_b);

  BigInt c;
  c.low_parts = NULL;
  mul_bigint(&a, &b, &c);

  print_bigint(&c);
  print_bits_bigint(&c);

  sum_bigint(&a, &b);
  print_bigint(&a);

  printf("%ld\n", -12300000000000000 + 34590345069540);
}
