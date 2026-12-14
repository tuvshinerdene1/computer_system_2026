/*
 * tsh - A tiny shell program with job control
 *
 * <Put your name and login ID here>
 * Tuvshin-Erdene 23b1num0869
 */
#include <asm-generic/errno-base.h>
#include <bits/types/sigset_t.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

/* Misc manifest constants */
#define MAXLINE    1024   /* max line size */
#define MAXARGS     128   /* max args on a command line */
#define MAXJOBS      16   /* max jobs at any point in time */
#define MAXJID    1<<16   /* max job ID */

/* Job states */
#define UNDEF 0 /* undefined */
#define FG 1    /* running in foreground */
#define BG 2    /* running in background */
#define ST 3    /* stopped */

/*
 * Jobs states: FG (foreground), BG (background), ST (stopped)
 * Job state transitions and enabling actions:
 *     FG -> ST  : ctrl-z
 *     ST -> FG  : fg command
 *     ST -> BG  : bg command
 *     BG -> FG  : fg command
 * At most 1 job can be in the FG state.
 */

/* Global variables */
extern char **environ;      /* defined in libc */
char prompt[] = "tsh> ";    /* command line prompt (DO NOT CHANGE) */
int verbose = 0;            /* if true, print additional output */
int nextjid = 1;            /* next job ID to allocate */
char sbuf[MAXLINE];         /* for composing sprintf messages */

struct job_t {              /* The job struct */
    pid_t pid;              /* job PID */
    int jid;                /* job ID [1, 2, ...] */
    int state;              /* UNDEF, BG, FG, or ST */
    char cmdline[MAXLINE];  /* command line */
};
struct job_t jobs[MAXJOBS]; /* The job list */
/* End global variables */


/* Function prototypes */

/* Here are the functions that you will implement */
void eval(char *cmdline);
int builtin_cmd(char **argv);
void do_bgfg(char **argv);
void waitfg(pid_t pid);

void sigchld_handler(int sig);
void sigtstp_handler(int sig);
void sigint_handler(int sig);

/* Here are helper routines that we've provided for you */
int parseline(const char *cmdline, char **argv);
void sigquit_handler(int sig);

void clearjob(struct job_t *job);
void initjobs(struct job_t *jobs);
int maxjid(struct job_t *jobs);
int addjob(struct job_t *jobs, pid_t pid, int state, char *cmdline);
int deletejob(struct job_t *jobs, pid_t pid);
pid_t fgpid(struct job_t *jobs);
struct job_t *getjobpid(struct job_t *jobs, pid_t pid);
struct job_t *getjobjid(struct job_t *jobs, int jid);
int pid2jid(pid_t pid);
void listjobs(struct job_t *jobs);

void usage(void);
void unix_error(char *msg);
void app_error(char *msg);
typedef void handler_t(int);
handler_t *Signal(int signum, handler_t *handler);

/*
 * main - The shell's main routine
 */
int main(int argc, char **argv)
{
    char c;
    char cmdline[MAXLINE];
    int emit_prompt = 1; /* emit prompt (default) */

    /* Redirect stderr to stdout (so that driver will get all output
     * on the pipe connected to stdout) */
    dup2(1, 2);

    /* Parse the command line */
    while ((c = getopt(argc, argv, "hvp")) != EOF) {
        switch (c) {
        case 'h':             /* print help message */
            usage();
	    break;
        case 'v':             /* emit additional diagnostic info */
            verbose = 1;
	    break;
        case 'p':             /* don't print a prompt */
            emit_prompt = 0;  /* handy for automatic testing */
	    break;
	default:
            usage();
	}
    }

    /* Install the signal handlers */

    /* These are the ones you will need to implement */
    Signal(SIGINT,  sigint_handler);   /* ctrl-c */
    Signal(SIGTSTP, sigtstp_handler);  /* ctrl-z */
    Signal(SIGCHLD, sigchld_handler);  /* Terminated or stopped child */

    /* This one provides a clean way to kill the shell */
    Signal(SIGQUIT, sigquit_handler);

    /* Initialize the job list */
    initjobs(jobs);

    /* Execute the shell's read/eval loop */
    while (1) {

	/* Read command line */
	if (emit_prompt) {
	    printf("%s", prompt);
	    fflush(stdout);
	}
	if ((fgets(cmdline, MAXLINE, stdin) == NULL) && ferror(stdin))
	    app_error("fgets error");
	if (feof(stdin)) { /* End of file (ctrl-d) */
	    fflush(stdout);
	    exit(0);
	}

	/* Evaluate the command line */
	eval(cmdline);
	fflush(stdout);
	fflush(stdout);
    }

    exit(0); /* control never reaches here */
}

/*
 * eval - Evaluate the command line that the user has just typed in
 *
 * If the user has requested a built-in command (quit, jobs, bg or fg)
 * then execute it immediately. Otherwise, fork a child process and
 * run the job in the context of the child. If the job is running in
 * the foreground, wait for it to terminate and then return.  Note:
 * each child process must have a unique process group ID so that our
 * background children don't receive SIGINT (SIGTSTP) from the kernel
 * when we type ctrl-c (ctrl-z) at the keyboard.
*/
void eval(char *cmdline)
{
    // блоклох сигналууд
    sigset_t block_set;
    // блоклохоос өмнөх сигналууд
    sigset_t old_set;
    char *argv[MAXARGS];

    // мөрийг үг болгон салгана.
    int bg  = parseline(cmdline, argv);

    // блоклох сигналыг нэмэхээс өмнө хоосолж байна.
    if (sigemptyset(&block_set) == -1){
        unix_error("sigemptyset error");
        return;
    }

    // SIGCHLD сигналыг блоклох сигналуудад нэмж байна.
    if (sigaddset(&block_set, SIGCHLD) == -1){
        unix_error("sigaddset error");
        return;
    }
    // хоосон мөр
    if (argv[0] == NULL){
        return;
    }

    // built in коммандыг тусад нь ажиллуулна.
    if (builtin_cmd(argv) != 0){
        return;
    }

    //fork() хийхээс өмнө SIGCHLD сигналыг блок хийж байна. Учир нь addjob() дуудагдахаас өмнө хүүхэд процесс ажиллаж дуусаад sigchld_handler-р хураалагдах магадлалтай.
    if (sigprocmask(SIG_BLOCK, &block_set, &old_set)==-1){
        unix_error("sigprocmask error");
        return;
    }

    // хүүхэд процесс үүсгэж байна.
    pid_t pid = fork();
    if (pid < 0){
        unix_error("fork error");
        return;
    }
    // хүүхэд процесс
    if (pid == 0){
        //хүүхдийг тусдаа процессын бүлэгт оруулснаар гараас ctrl+c ирэхэд shell аль job-д дамжуулахыг шийднэ
        setpgid(0, 0);
        //хүүхэд блоклогдсон SIGCHLD-г өвлөн авсан тул хуучин маскийг сэргээнэ. ингэвэл ажиллуулах програм хэвийн маскаар ажиллана.
        sigprocmask(SIG_SETMASK, &old_set, NULL);
        /* процессыг програмаар солино. execve зөвхөн алдаа гарвал буцдаг тул printf ажиллавал команд олдсонгүй гэсэн үг. */
        if (execve(argv[0], argv, environ)){
            printf("%s: Command not found\n", argv[0]);
            exit(0);
        }

    }
    // эцэг процесс
    //SIGCHLD блоклогдсон байхад job-г бүртгэнэ. тэгвэл job жагсаалтад орохоос өмнө handler ажиллах боломжгүй
    addjob(jobs, pid, bg ? BG : FG, cmdline);
    //SIGCHLD-г нээж байна.
    sigprocmask(SIG_SETMASK, &old_set, NULL);
    int jid = pid2jid(pid);
    if (bg){
        // background: job-ын мэдээллийг хэвлээд шууд prompt руу буцна.
        printf("[%d] (%d) %s", jid, pid, cmdline);
    }
    else{
         // foreground: ажил дуусах эсвэл зогсох хүртэл хүлээнэ.
        waitfg(pid);
    }
    return;
}

/*
 * parseline - Parse the command line and build the argv array.
 *
 * Characters enclosed in single quotes are treated as a single
 * argument.  Return true if the user has requested a BG job, false if
 * the user has requested a FG job.
 */
int parseline(const char *cmdline, char **argv)
{
    static char array[MAXLINE]; /* holds local copy of command line */
    char *buf = array;          /* ptr that traverses command line */
    char *delim;                /* points to first space delimiter */
    int argc;                   /* number of args */
    int bg;                     /* background job? */

    strcpy(buf, cmdline);
    buf[strlen(buf)-1] = ' ';  /* replace trailing '\n' with space */
    while (*buf && (*buf == ' ')) /* ignore leading spaces */
	buf++;

    /* Build the argv list */
    argc = 0;
    if (*buf == '\'') {
	buf++;
	delim = strchr(buf, '\'');
    }
    else {
	delim = strchr(buf, ' ');
    }

    while (delim) {
	argv[argc++] = buf;
	*delim = '\0';
	buf = delim + 1;
	while (*buf && (*buf == ' ')) /* ignore spaces */
	       buf++;

	if (*buf == '\'') {
	    buf++;
	    delim = strchr(buf, '\'');
	}
	else {
	    delim = strchr(buf, ' ');
	}
    }
    argv[argc] = NULL;

    if (argc == 0)  /* ignore blank line */
	return 1;

    /* should the job run in the background? */
    if ((bg = (*argv[argc-1] == '&')) != 0) {
	argv[--argc] = NULL;
    }
    return bg;
}

/*
 * builtin_cmd - If the user has typed a built-in command then execute
 *    it immediately.
 */
int builtin_cmd(char **argv)
{
    sigset_t block_set ;
    sigset_t old_set;
    // quit комманд shell-ийг дуусгана
    if (strcmp(argv[0], "quit") == 0){
        exit(0);
        return 1;
    }
    //jobs: ажлын жагсаалтыг хэвлэнэ. хэвлэж байх үед handler ажлыг устгах эсвэл өөрчлөхгүйн тулд SIGCHLD-г блоклоно
    else if (strcmp(argv[0], "jobs") == 0){
        sigemptyset(&block_set);
        sigaddset(&block_set, SIGCHLD);
        sigprocmask(SIG_BLOCK, &block_set, &old_set);
        listjobs(jobs);
        sigprocmask(SIG_SETMASK, &old_set, NULL);
        return 1;
    }
    // bg / fg: хоёуланг нь do_bgfg гүйцэтгэнэ
    else if ((strcmp(argv[0], "bg")== 0) || (strcmp(argv[0], "fg")==0)){
        do_bgfg(argv);
        return 1;
    }
    // ганц '&': ажиллуулах зүйлгүй тул юу ч хийхгүй
    else if (strcmp(argv[0], "&")==0){
        return 1;
    }

    return 0;     /* not a builtin command */
}

/*
 * do_bgfg - Execute the builtin bg and fg commands
 */
void do_bgfg(char **argv)
{
    struct job_t *job;
    if (argv[1] == NULL){
        printf("%s command requires PID or %%jobid argument\n", argv[0] );
        return;
    }
        //job-г job ID-гаар хайна
    if (argv[1][0] == '%'){
        int job_id = atoi(&argv[1][1]);
        job = getjobjid(jobs, job_id);
        if (job == NULL){
            printf("%s: No such job\n", argv[1]);
            return;
        }
    }
        //  ажлыг процессын ID-гаар хайна
    else if (isdigit(argv[1][0])){
        pid_t pid = atoi(argv[1]);
        job = getjobpid(jobs, pid);
        if (job == NULL){
            printf("(%s): No such process\n", argv[1]);
            return;
        }
    }
    // бусад тохиолдол нь бичлэгийн алдаа
    else {
        printf("%s: argument must be a PID or %%jobid\n", argv[0]);
        return;
    }

    if(strcmp(argv[0], "bg")==0){
        //background ажиллаж байна гэж тэмдэглээд, ажлын процессын бүлгийн бүх процессыг сэрээнэ (сөрөг pid =  бүлэг бүтнээрээ)
        job->state = BG;
        kill(-(job->pid), SIGCONT);
        printf("[%d] (%d) %s",pid2jid(job->pid), job->pid, job->cmdline );
    }
    else if (strcmp(argv[0], "fg")==0){
        // foreground гэж тэмдэглээд, бүхэл бүлгийг сэрээж, урд талд эхлүүлсэн ажлын адилаар хүлээнэ.
        job->state = FG;
        kill(-(job->pid), SIGCONT);
        waitfg(job->pid);
    }
    return;
}

/*
 * waitfg - Block until process pid is no longer the foreground process
 */
void waitfg(pid_t pid)
{
    // check болон sleep 2-ын хооронд handler-г ажиллуулахгүйн тулд SIGCHLD-г блоклоно
    sigset_t block_set, old_set;
    sigemptyset(&block_set);
    sigaddset(&block_set, SIGCHLD);
    sigprocmask(SIG_BLOCK, &block_set, &old_set);
    struct job_t *job = getjobpid(jobs, pid);
    // job аль хэдийн хураагдсан
    if (job == NULL){
        sigprocmask(SIG_SETMASK, &old_set, NULL);
        return;
    }
    /* sigsuspend  old_set руу шилжиж (SIGCHLD нээгдэнэ),
     * handler ажиллах хүртэл унтаад, буцахаасаа өмнө SIGCHLD-г дахин
     * хаана. job устгагдах  эсвэл зогсох  үед
     * давталт дуусна */
    while(job->state == FG){
        sigsuspend(&old_set);
    }
    // Функц эхлэх үеийн маскийг  сэргээнэ
    sigprocmask(SIG_SETMASK, &old_set, NULL);
    return;
}

/*****************
 * Signal handlers
 *****************/

/*
 * sigchld_handler - The kernel sends a SIGCHLD to the shell whenever
 *     a child job terminates (becomes a zombie), or stops because it
 *     received a SIGSTOP or SIGTSTP signal. The handler reaps all
 *     available zombie children, but doesn't wait for any other
 *     currently running children to terminate.
 */
void sigchld_handler(int sig)
{
    // errno-г хадгална: waitpid errno-г өөрчилж болох бөгөөд энэ handler үндсэн програмыг errno уншиж байх үед нь тасалж магадгүй
    int error = errno;
    pid_t pid;
    pid_t jid;
    int status;
    sigset_t all_set;
    sigset_t old_set;
    sigfillset(&all_set);
    // дохионууд дараалалд байдаггүй: нэг SIGCHLD хэд хэдэн хүүхдийг
    // илэрхийлж болох тул бэлэн хүүхэд дуустал давтана
    //   -1         : дурын хүүхэд
    //   WNOHANG    : бэлэн хүүхэд байхгүй бол шууд 0 буцаана (хэзээ ч
    //                хүлээж гацахгүй)
    //   WUNTRACED  : дууссанаас гадна зогссон хүүхдийг ч мэдээлнэ
    while(( pid = waitpid(-1, &status, WNOHANG | WUNTRACED))>0){
        // job жагсаалтыг өөрчлөх үед бүх дохиог хаана. хэрэв хаахгүй бол job жагсаалт алдаатай болох эрсдэлтэй.
        sigprocmask(SIG_BLOCK, &all_set, &old_set);
        // 1-р тохиолдол: хэвийн дууссан
        if(WIFEXITED(status)){
            deletejob(jobs, pid);
        }
        // 2-р тохиолдол: барьж аваагүй дохионоос болж зогссон
        else if(WIFSIGNALED(status)){
            jid = pid2jid(pid);
            printf("Job [%d] (%d) terminated by signal %d\n",jid, pid, WTERMSIG(status) );
            deletejob(jobs, pid);
        }
        // 3-р тохиолдол: түр зогссон
        else if (WIFSTOPPED(status)){
            struct job_t *job= getjobpid(jobs, pid);
            // job жагсаалтад байхгүй: маскийг сэргээгээд бусдыг үргэлжлүүлэн цуглуулна
            if(job == NULL){
                sigprocmask(SIG_SETMASK, &old_set, NULL);
                continue;
            }
            job->state = ST;
            printf("Job [%d] (%d) stopped by signal %d\n", job->jid,pid,WSTOPSIG(status));
        }
        //давталт бүрийн төгсгөлд маскийг сэргээнэ
        sigprocmask(SIG_SETMASK, &old_set, NULL);

    }
    // давталт pid == 0 эсвэл pid == -1 ба errno == ECHILD  үед дуусна. бусад тохиолдолд алдаа гарсан гэсэн үг
    if (pid == -1 && errno != ECHILD){
        unix_error("sigchld_handler error");
    }
    errno = error;
    return;
}

/*
 * sigint_handler - The kernel sends a SIGINT to the shell whenver the
 *    user types ctrl-c at the keyboard.  Catch it and send it along
 *    to the foreground job.
 */
void sigint_handler(int sig)
{
    int error = errno;
    int pid = fgpid(jobs);
    // foreground job байгаа үед л дамжуулна: kill(-0, sig) нь shell-ийг устгана
    if (pid != 0){
        //сөрөг pid: ажлын процессын бүлгийн бүх процесст илгээнэ. job жагсаалтыг дараа нь sigchld_handler шинэчилнэ
        kill(-pid, sig);
    }
    errno = error;
    return;
}

/*
 * sigtstp_handler - The kernel sends a SIGTSTP to the shell whenever
 *     the user types ctrl-z at the keyboard. Catch it and suspend the
 *     foreground job by sending it a SIGTSTP.
 */
void sigtstp_handler(int sig)
{
    int error = errno;
    int pid = fgpid(jobs);
    if (pid != 0){
        //процессын бүлгийг бүхэлд нь зогсооно. төлвийг ST болгох ба "stopped by signal" мэдээллийг sigchld_handler гүйцэтгэнэ
        //
        kill(-pid, sig);
    }
    errno = error;
    return;
}
/*********************
 * End signal handlers
 *********************/

/***********************************************
 * Helper routines that manipulate the job list
 **********************************************/

/* clearjob - Clear the entries in a job struct */
void clearjob(struct job_t *job) {
    job->pid = 0;
    job->jid = 0;
    job->state = UNDEF;
    job->cmdline[0] = '\0';
}

/* initjobs - Initialize the job list */
void initjobs(struct job_t *jobs) {
    int i;

    for (i = 0; i < MAXJOBS; i++)
	clearjob(&jobs[i]);
}

/* maxjid - Returns largest allocated job ID */
int maxjid(struct job_t *jobs)
{
    int i, max=0;

    for (i = 0; i < MAXJOBS; i++)
	if (jobs[i].jid > max)
	    max = jobs[i].jid;
    return max;
}

/* addjob - Add a job to the job list */
int addjob(struct job_t *jobs, pid_t pid, int state, char *cmdline)
{
    int i;

    if (pid < 1)
	return 0;

    for (i = 0; i < MAXJOBS; i++) {
	if (jobs[i].pid == 0) {
	    jobs[i].pid = pid;
	    jobs[i].state = state;
	    jobs[i].jid = nextjid++;
	    if (nextjid > MAXJOBS)
		nextjid = 1;
	    strcpy(jobs[i].cmdline, cmdline);
  	    if(verbose){
	        printf("Added job [%d] %d %s\n", jobs[i].jid, jobs[i].pid, jobs[i].cmdline);
            }
            return 1;
	}
    }
    printf("Tried to create too many jobs\n");
    return 0;
}

/* deletejob - Delete a job whose PID=pid from the job list */
int deletejob(struct job_t *jobs, pid_t pid)
{
    int i;

    if (pid < 1)
	return 0;

    for (i = 0; i < MAXJOBS; i++) {
	if (jobs[i].pid == pid) {
	    clearjob(&jobs[i]);
	    nextjid = maxjid(jobs)+1;
	    return 1;
	}
    }
    return 0;
}

/* fgpid - Return PID of current foreground job, 0 if no such job */
pid_t fgpid(struct job_t *jobs) {
    int i;

    for (i = 0; i < MAXJOBS; i++)
	if (jobs[i].state == FG)
	    return jobs[i].pid;
    return 0;
}

/* getjobpid  - Find a job (by PID) on the job list */
struct job_t *getjobpid(struct job_t *jobs, pid_t pid) {
    int i;

    if (pid < 1)
	return NULL;
    for (i = 0; i < MAXJOBS; i++)
	if (jobs[i].pid == pid)
	    return &jobs[i];
    return NULL;
}

/* getjobjid  - Find a job (by JID) on the job list */
struct job_t *getjobjid(struct job_t *jobs, int jid)
{
    int i;

    if (jid < 1)
	return NULL;
    for (i = 0; i < MAXJOBS; i++)
	if (jobs[i].jid == jid)
	    return &jobs[i];
    return NULL;
}

/* pid2jid - Map process ID to job ID */
int pid2jid(pid_t pid)
{
    int i;

    if (pid < 1)
	return 0;
    for (i = 0; i < MAXJOBS; i++)
	if (jobs[i].pid == pid) {
            return jobs[i].jid;
        }
    return 0;
}

/* listjobs - Print the job list */
void listjobs(struct job_t *jobs)
{
    int i;

    for (i = 0; i < MAXJOBS; i++) {
	if (jobs[i].pid != 0) {
	    printf("[%d] (%d) ", jobs[i].jid, jobs[i].pid);
	    switch (jobs[i].state) {
		case BG:
		    printf("Running ");
		    break;
		case FG:
		    printf("Foreground ");
		    break;
		case ST:
		    printf("Stopped ");
		    break;
	    default:
		    printf("listjobs: Internal error: job[%d].state=%d ",
			   i, jobs[i].state);
	    }
	    printf("%s", jobs[i].cmdline);
	}
    }
}
/******************************
 * end job list helper routines
 ******************************/


/***********************
 * Other helper routines
 ***********************/

/*
 * usage - print a help message
 */
void usage(void)
{
    printf("Usage: shell [-hvp]\n");
    printf("   -h   print this message\n");
    printf("   -v   print additional diagnostic information\n");
    printf("   -p   do not emit a command prompt\n");
    exit(1);
}

/*
 * unix_error - unix-style error routine
 */
void unix_error(char *msg)
{
    fprintf(stdout, "%s: %s\n", msg, strerror(errno));
    exit(1);
}

/*
 * app_error - application-style error routine
 */
void app_error(char *msg)
{
    fprintf(stdout, "%s\n", msg);
    exit(1);
}

/*
 * Signal - wrapper for the sigaction function
 */
handler_t *Signal(int signum, handler_t *handler)
{
    struct sigaction action, old_action;

    action.sa_handler = handler;
    sigemptyset(&action.sa_mask); /* block sigs of type being handled */
    action.sa_flags = SA_RESTART; /* restart syscalls if possible */

    if (sigaction(signum, &action, &old_action) < 0)
	unix_error("Signal error");
    return (old_action.sa_handler);
}

/*
 * sigquit_handler - The driver program can gracefully terminate the
 *    child shell by sending it a SIGQUIT signal.
 */
void sigquit_handler(int sig)
{
    printf("Terminating after receipt of SIGQUIT signal\n");
    exit(1);
}
