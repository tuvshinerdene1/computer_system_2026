#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
int main(){
    printf("A\n");
    if (fork()==0){
        printf("B\n");
        if (fork() == 0){
            printf("C\n");
            exit(0);
        }
    }
    printf("D\n");
    exit(0);
}