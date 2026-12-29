#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct SaltorPredictor SaltorPredictor;
SaltorPredictor *saltor_create(void);
void saltor_destroy(SaltorPredictor *predictor);
// Returns the number of UTF-16 ends, or -1 on failure. All buffers are caller-owned.
ptrdiff_t saltor_ends(const SaltorPredictor *predictor, const uint8_t *input,
                      size_t bytes, uint32_t *output, size_t capacity);
