#pragma once
typedef int jmp_buf[4];
int setjmp(jmp_buf env);
_Noreturn void longjmp(jmp_buf env, int val);
