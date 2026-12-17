#ifndef _S3_H_
#define _S3_H_

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <glob.h>
#include <signal.h>

// line_edit params
#define HISTORY_MAX 100
#define MAX_MATCHES 50
#define KEY_UP 65
#define KEY_DOWN 66
#define KEY_LEFT 68
#define KEY_RIGHT 67
#define KEY_ENTER 10
#define KEY_BACKSPACE 127
#define KEY_ESCAPE 27
#define KEY_DELETE_1 51
#define KEY_DELETE_2 126
#define KEY_TAB 9

///Constants for array sizes, defined for clarity and code readability
#define MAX_LINE 1024
#define MAX_ARGS 128
#define MAX_PROMPT_LEN 256
#define PIPE_READ 0
#define PIPE_WRITE 1

///Enum for readable argument indices
enum ArgIndex
{
    ARG_PROGNAME,
    ARG_1,
    ARG_2,
    ARG_3,
};

///With inline functions, the compiler replaces the function call 
///with the actual function code;
///inline improves speed and readability; meant for short functions (a few lines).
///the static here avoids linker errors from multiple definitions (needed with inline).
static inline void reap()
{
    int status;
    pid_t pid = wait(&status);
    // child was stopped by Ctrl+C: move the next prompt onto a new line, like bash
    if (pid > 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGINT) {
        printf("\n");
    }
}

///Shell I/O and related functions
void read_command_line(char line[]);
int read_line_edited(const char prompt[], char line[]);
void construct_shell_prompt(char shell_prompt[]);
void parse_command(char line[], char *args[], int *argsc);
void parse_command_with_delimiter(char line[], char *args[], int *argsc, const char *delimiter);
int command_with_redirection(char line[]);
int command_with_pipes(char line[]);
int batched_command(char line[]);
void run_single_command(char line[]);
int is_blank(char *s);
int is_subshell(char *s);
void subshell_args(char *s, char*args[], int *argsc);
int brackets_balanced(char *s);
int has_unquoted(char *s, char c);
int quotes_balanced(char *s);

int is_cd(char *args[], int argsc);
void run_cd(char *args[], int argsc);

void run_line(char line[]);
/// Child functions
void child(char* args[], int argsc);
void redirect_input(char* file);
void redirect_output(char* file, int append);


///Program launching functions 
void launch_program(char* args[], int argsc, int *in_pipe, int *out_pipe);
void launch_program_with_redirection(char* args[], int argsc, int* in_pipe, int* out_pipe);
void launch_program_with_pipes(char* piped_args[], int piped_argsc);

/// helper functions
void parent_close_pipes(int* out_pipe, int* in_pipe);
void child_connect_pipes(int* out_pipe, int* in_pipe);

#endif