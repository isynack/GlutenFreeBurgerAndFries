# make -C digital/platform/pic24 -f ramp.mk
override BUILD := build/ramp
override SRCS := main.c platform.c ramp_test.c $(filter-out lib/uart.c,$(wildcard lib/*.c)) $(wildcard lib/*.s) $(filter-out ../../core/src/main.c ../../core/src/demo_course.c,$(wildcard ../../core/src/*.c))
include xc16.mk
