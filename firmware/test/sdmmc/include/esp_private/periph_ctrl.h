#pragma once
#define PERIPH_RCC_ATOMIC() for (int __DECLARE_RCC_ATOMIC_ENV __attribute__((unused)) = 0, once_ = 1; once_; once_ = 0)
