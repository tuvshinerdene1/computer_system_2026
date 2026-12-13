#include <stdio.h>
#include <unistd.h>
#include <signal.h>

void handle_sigint(int sig){

}

unsigned int wakeup(unsigned int secs){
    unsigned int remaining = sleep(secs);
    unsigned int slept = secs - remaining;

    printf("Slept for %u seconds\n", slept);

    return slept;
}

int main(){
    unsigned secs;
    printf("secs=");
    scanf("%u", &secs);

    signal(SIGINT, handle_sigint);

    wakeup(secs);

    printf("program finished normally\n");
    return 0;
}