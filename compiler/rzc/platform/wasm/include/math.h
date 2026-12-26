#pragma once
double fabs(double x);
double floor(double x);
double ceil(double x);
double sqrt(double x);
int isnan(double x);
int isinf(double x);
int isfinite(double x);
#define HUGE_VAL (__builtin_huge_val())
#define INFINITY (__builtin_inff())
#define NAN (__builtin_nanf(""))
