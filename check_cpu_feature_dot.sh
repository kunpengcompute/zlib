#! /bin/sh
rm -f test_dot
echo "#include <arm_neon.h>
#include <signal.h>
#include <stdlib.h>

void ill_handler(int s){
    exit(1);
}

int main() {
    signal(SIGILL, ill_handler);
    vaddvq_u32(vdotq_u32(vdupq_n_u32(1), vdupq_n_u8(1), vdupq_n_u8(1)));
}" | gcc -o test_dot -march=armv8.2-a+dotprod -xc -
./test_dot 2>/dev/null
res=$?

if [ "$res" == "0" ]
then
  echo "-march=armv8.2-a+crc+dotprod -DARM_DOT"
else
  echo "-march=armv8-a+crc"
fi