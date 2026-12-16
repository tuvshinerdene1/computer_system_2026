#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <wait.h>
#include <errno.h>
#include <string.h>

void unix_error(char *msg){
    fprintf(stderr, "%s: %s\n", msg, strerror(errno));
    exit(0);
}

void sigint_handler(int sig){
    printf("\nso you think you can stop the bomb with ctrl-c, do you? \n");
    sleep(2);
    printf("Well...\n");
    fflush(stdout);
    sleep(1);
    printf("Ok. :-)\n");
    exit(0);
}

void sigint_blocker(int wait_duration){
    sigset_t mask, prev_mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);

    sigprocmask(SIG_BLOCK, &mask, &prev_mask);
    printf("\n ctrl-c blocked. you cant interrupt for %d seconds", wait_duration);

    sleep(wait_duration);

    sigprocmask(SIG_SETMASK, &prev_mask, NULL);
    printf("\n you can now interrupt with ctrl-c :-)\n");
    while(1){
        sleep(1);
    }
}

int main(){
    // if (signal(SIGINT, sigint_handler) == SIG_ERR){
    //     unix_error("signal error");
    // }

    // pause();
    sigint_blocker(5);

    return 0;
}