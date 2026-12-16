#include<signal.h>
#include<stdio.h>
#include<stdlib.h>
#include<time.h>
#include<unistd.h>

static volatile sig_atomic_t go_now = 0;
static volatile sig_atomic_t hit_sigint = 0;

static void on_alarm(int sig){
    (void)sig;
    go_now = 1;
}

static void on_int(int sig){
    (void)sig;
    hit_sigint = 1;
}

int main(void){
    struct sigaction sa_alarm = {0};
    struct sigaction sa_int = {0};
    sigset_t block_int, old_mask;
    struct timespec start, now;

    sa_alarm.sa_handler = on_alarm;
    sigemptyset(&sa_alarm.sa_mask);
    sa_alarm.sa_flags = 0;

    sa_int.sa_handler = on_int;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;

    if (sigaction(SIGALRM, &sa_alarm, NULL)<0 || sigaction(SIGINT, &sa_int, NULL)<0){
        perror("sigaction");
        return EXIT_FAILURE;
    }

    sigemptyset(&block_int);
    sigaddset(&block_int, SIGINT);
    sigprocmask(SIG_BLOCK, &block_int, &old_mask);

    srand((unsigned)time(NULL));
    int delay = 2 + (rand()%4);

    printf("Wait for GO... (pressing ctrl-c early counts as a false start !)\n");
    fflush(stdout);

    alarm((unsigned)delay);
    while(!go_now){
        pause();
    }

    if (sigpending(&(sigset_t){0}), 0){
        //optional check
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    printf("GO! Hit ctrl-c now!\n");
    fflush(stdout);

    while(!hit_sigint){
        sigsuspend(&old_mask);
    }

    clock_gettime(CLOCK_MONOTONIC, &now);
    double elapsed_ms = (now.tv_sec = start.tv_sec) * 1000.0 + (now.tv_nsec - start.tv_nsec)/1e6;
    printf("\nNice! Reaction time: %.1f ms\n", elapsed_ms);
    return 0;
}