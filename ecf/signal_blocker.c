#include<signal.h>
#include<stdio.h>
#include<stdlib.h>
#include<unistd.h>

static volatile sig_atomic_t got_sigint = 0;

void sigint_handler(int sig){
    (void) sig;
    got_sigint = 1;
}

void sigint_blocker(int wait_duration){
    sigset_t mask, prev_mask, pending;

    sigemptyset(&mask);
    sigemptyset(&prev_mask);
    sigaddset(&mask, SIGINT);

    if (sigprocmask(SIG_BLOCK, &mask, &prev_mask) < 0){
        perror("sigprocmask block");
        exit(EXIT_FAILURE);
    }

    printf("\nSIGINT blocked for %d seconds. Try pressing ctrl+c now...\n", wait_duration);
    fflush(stdout);
    sleep(wait_duration);

    if (sigpending(&pending) == 0 && sigismember(&pending, SIGINT)){
        printf("SIGINT is pending! Unblocking now to see delivery...\n");
        fflush(stdout);
    }
    else {
        printf("No SIGINT was pending. Unblocking now...\n");
        fflush(stdout);
    }

    if(sigprocmask(SIG_SETMASK, &prev_mask, NULL)< 0){
        perror("sigprocmask restore");
        exit(EXIT_FAILURE);
    }

    if (got_sigint){
        printf("Caught deferred SIGINT! Exiting cleanly.\n");
        return;
    }

    printf("You can now interrupt with ctrl-c :-)\n");
    while(1){
        sleep(1);
    }
}

int main(void){
    struct sigaction sa;
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL)<0){
        perror("sigaction");
        return EXIT_FAILURE;
    }

    sigint_blocker(5);
    return 0;
}