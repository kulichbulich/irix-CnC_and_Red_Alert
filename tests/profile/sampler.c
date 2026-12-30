/*
** Sampling profiler for Linux, loaded into an unchanged program:
**
**   gcc -O2 -fPIC -shared -o sampler.so sampler.c
**   SAMPLER_OUT=samples.txt LD_PRELOAD=./sampler.so ./rasdl
**   ./report.py rasdl samples.txt
**
** A timer that counts CPU time interrupts the program and the handler stores the
** call chain. It follows the frame pointers, so compile the program with
** -fno-omit-frame-pointer. Needs no rights, unlike perf.
**
** With SAMPLER_WAIT=1 it starts when the program receives SIGUSR2. Only the main
** thread is recorded.
*/
#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <ucontext.h>

#define DEPTH 48
#define MAX_SAMPLES 400000

typedef struct { uintptr_t pc[DEPTH]; } Sample;

static Sample *Samples;
static volatile unsigned Count;
static uintptr_t StackTop;
static pthread_t MainThread;

static void Handler(int number, siginfo_t *info, void *data)
{
	ucontext_t *context = (ucontext_t *)data;
	uintptr_t pc = (uintptr_t)context->uc_mcontext.gregs[REG_RIP];
	uintptr_t frame = (uintptr_t)context->uc_mcontext.gregs[REG_RBP];
	uintptr_t low = (uintptr_t)context->uc_mcontext.gregs[REG_RSP];
	Sample *sample;
	int i;

	(void)number; (void)info;
	if (!pthread_equal(pthread_self(), MainThread) || Count >= MAX_SAMPLES) {
		return;
	}
	sample = &Samples[Count++];
	sample->pc[0] = pc;
	for (i = 1; i < DEPTH; i++) {
		/* libraries may use the register for something else */
		if (frame < low || frame > StackTop - 16 || (frame & 7)) {
			break;
		}
		sample->pc[i] = ((uintptr_t *)frame)[1];
		low = frame + 1;
		frame = ((uintptr_t *)frame)[0];
	}
	if (i < DEPTH) {
		sample->pc[i] = 0;
	}
}

static int First_Object(struct dl_phdr_info *info, size_t size, void *data)
{
	(void)size;
	*(uintptr_t *)data = info->dlpi_addr;
	return 1;
}

static void Write(void)
{
	struct itimerval off;
	const char *name = getenv("SAMPLER_OUT");
	uintptr_t base = 0;
	FILE *file;
	unsigned i;
	int j;

	memset(&off, 0, sizeof(off));
	setitimer(ITIMER_PROF, &off, NULL);
	dl_iterate_phdr(First_Object, &base);
	file = fopen(name ? name : "samples.txt", "w");
	if (!file) {
		return;
	}
	for (i = 0; i < Count; i++) {
		/* Name the library, unless it is the program itself. */
		Dl_info where;
		if (dladdr((void *)Samples[i].pc[0], &where) && (uintptr_t)where.dli_fbase != base) {
			const char *slash = strrchr(where.dli_fname, '/');
			fprintf(file, "@%s ", slash ? slash + 1 : where.dli_fname);
		}
		for (j = 0; j < DEPTH && Samples[i].pc[j]; j++) {
			fprintf(file, "%lx ", (unsigned long)(Samples[i].pc[j] - base));
		}
		fputc('\n', file);
	}
	fclose(file);
}

static void Start_Timer(int number)
{
	struct itimerval timer;

	(void)number;
	timer.it_interval.tv_sec = 0;
	timer.it_interval.tv_usec = 1000;
	timer.it_value = timer.it_interval;
	setitimer(ITIMER_PROF, &timer, NULL);
}

__attribute__((constructor)) static void Start(void)
{
	struct sigaction action;
	int marker;

	Samples = (Sample *)calloc(MAX_SAMPLES, sizeof(Sample));
	if (!Samples) {
		return;
	}
	MainThread = pthread_self();
	StackTop = (uintptr_t)&marker + 0x4000;
	{
		pthread_attr_t attr;
		void *address;
		size_t size;
		if (pthread_getattr_np(MainThread, &attr) == 0) {
			pthread_attr_getstack(&attr, &address, &size);
			StackTop = (uintptr_t)address + size;
			pthread_attr_destroy(&attr);
		}
	}
	atexit(Write);

	memset(&action, 0, sizeof(action));
	action.sa_sigaction = Handler;
	action.sa_flags = SA_SIGINFO | SA_RESTART;
	sigaction(SIGPROF, &action, NULL);

	if (getenv("SAMPLER_WAIT")) {
		signal(SIGUSR2, Start_Timer);
	} else {
		Start_Timer(0);
	}
}
