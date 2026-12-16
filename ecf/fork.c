#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <wait.h>

#define N 10

void fork2(){
    printf("L0\n");
    fork();
    printf("L1\n");
    fork();
    printf("Bye\n");
}

void fork4(){
    printf("L0\n");
    if (fork() != 0){
        printf("L1\n");
        if(fork() != 0){
            printf("L2\n");
        }
    }
    printf("Bye\n");
}

void fork10(){
    pid_t pid[N];
    int i, child_status;

    for (i = 0; i < N; i++){
        if ((pid[i]= fork())==0){
            exit(100+i);
        }
    }

    for(i = 0; i < N; i++){
        pid_t wpid = wait(&child_status);
        if (WIFEXITED(child_status)){
            printf("Child %d terminated with exit status %d\n",wpid, WEXITSTATUS(child_status));
            printf("Child %d terminated with exit status %d\n",wpid, child_status);
        
        }
        else{
            printf("Child %d terminate abnormally\n", wpid);
        }
    }

}

void fork9(){
    int child_status;

    if (fork() == 0){
        printf("HC: hello from child\n");
        exit(0);
    }
    else {
        printf("HP: hello from parent\n");
        wait(&child_status);
        printf("CT: child has terminated\n");
    }
    printf("Bye\n");
}

void fork11(){
    pid_t pid[N];
    int i;
    int child_status;

    for(i = 0; i < N; i++){
        if ((pid[i] = fork()) == 0){
            exit(100+i);
        }
    }

    for(i = N-1; i>=0; i--){
        pid_t wpid = waitpid(pid[i], &child_status, 0);
        if (WIFEXITED(child_status)){
            printf("Child %d terminated with exit status %d\n", wpid, WEXITSTATUS(child_status));
        }
        else {
            printf("Child %d terminate abnormally\n", wpid);
        }
    }
}

void fork12(){
    pid_t pid[N];
    int i;
    int child_status;

    for (i = 0; i < N; i++){
        if ((pid[i] = fork()) == 0){
            while(1);
            printf("%d th child forked. going to next one", i);
        }
    }

    for (i = 0 ; i < N; i++){
        printf("killing process %d\n", pid[i]);
        kill(pid[i], SIGINT);
    }

    for (i = 0; i < N; i++){
        pid_t wpid = wait(&child_status);
        if (WIFEXITED(child_status)){
            printf("Child %d terminated with exit status %d\n", wpid, WEXITSTATUS(child_status));
        }
        else {
            printf("Child %d terminated abnormally\n", wpid);
        }
    }

}

int main(){
    // fork2();
    // printf("----------------\n");
    // fork4();

    // fork10();
    // fork9();
    // fork11();

    fork12();
    return 0;
}