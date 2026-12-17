#include "s3.h"

void construct_shell_prompt(char shell_prompt[])
{   
    char cwd[MAX_LINE];

    // fill out the box, if that fails, use the plain prompt
    if (getcwd(cwd, MAX_LINE) == NULL){
        strcpy(shell_prompt,"[s3]$ ");
        return;
    }
    // build "[<folder> s3]$ " into shell prompt
    snprintf(shell_prompt, MAX_PROMPT_LEN, "[%s s3]$ ", cwd); 
}

/// Prints a shell prompt and reads input from the user
void read_command_line(char line[]) {
    char shell_prompt[MAX_PROMPT_LEN];
    construct_shell_prompt(shell_prompt);

    if (isatty(STDIN_FILENO)) {
        // if input comes from terminal, use raw-mode line editor (arrow keys, history, tab)
        if (!read_line_edited(shell_prompt, line)) {
            printf("\n");
            exit(0);  // input ended
        }
    } else {
        // input piped or redirected (e.g. ./s3 < commands.txt): no prompt, plain fgets
        if (fgets(line, MAX_LINE, stdin) == NULL) {
            exit(0);  // end of input is normal, not an error
        }
        line[strcspn(line, "\n")] = '\0';  // remove newline (safe if there is none)
    }
}

void parse_command(char line[], char *args[], int *argsc)
{
    // splits line into words at spaces, except inside double quotes,
    // and removes the quote marks: echo "a b" -> {"echo", "a b", NULL}
    // each word is rebuilt in place, so there is no dynamic allocation
    int i = 0;      // read position
    *argsc = 0;

    while (*argsc < MAX_ARGS - 1) {
        while (line[i] == ' ') { i++; }     // skip spaces between words
        if (line[i] == '\0') { break; }     // no more words

        int w = i;                          // write position for this word
        args[(*argsc)++] = &line[w];
        int in_quotes = 0;

        // copy characters until an unquoted space or the end, dropping the quote marks
        while (line[i] != '\0' && (in_quotes || line[i] != ' ')) {
            if (line[i] == '"') {
                in_quotes = !in_quotes;
            } else {
                line[w++] = line[i];
            }
            i++;
        }

        int at_end = (line[i] == '\0');     // check before writing '\0' below
        line[w] = '\0';                     // end this word
        if (at_end) { break; }
        i++;                                // step past the space
    }

    args[*argsc] = NULL; // args must be null terminated
}

void parse_command_with_delimiter(char line[], char* args[], int *argsc, const char *delimiter) {
    // splits line at the delimiter (e.g. ";" or "|"),
    // but not inside brackets, so subshells stay in one piece
    int depth = 0;          // how many brackets deep we are
    char *start = &line[0]; // where the current piece begins
    *argsc = 0;

    int in_quotes = 0;
    for (int i = 0; line[i] != '\0'; i++){
        if (line[i] == '"'){
            in_quotes = !in_quotes;
        } else if (in_quotes){
            continue;                   // inside quotes: nothing is special
        } else if (line[i] == '('){
            depth ++;                   // one level deeper
        } else if (line[i] == ')'){
            depth --;                   // one level out
        } else if (line[i] == delimiter[0] && depth == 0){
            line[i] = '\0';
            if (!is_blank(start) &&  *argsc < MAX_ARGS - 1) {
                args[(*argsc)++] = start;
            }
            start = &line[i+1];
        }
    }
    // the last piece (after the final delimiter, or the whole line if none)
    if (!is_blank(start) && *argsc < MAX_ARGS - 1) {
        args[(*argsc)++] = start;
    }

    args[*argsc] = NULL; // args must be null terminated
}

// checks if command involves redirection
int command_with_redirection(char line[]) {
    // checks for < or > outside quotes (also matches >>)
    return has_unquoted(line, '<') || has_unquoted(line, '>');
}

int command_with_pipes(char line[]) {
    return has_unquoted(line, '|');
}

int batched_command(char line[]) {
    return has_unquoted(line, ';');
}

int is_cd(char *args[], int argsc){
    if (argsc == 0){
        return (0);
    } else if (strcmp(args[ARG_PROGNAME], "cd") == 0){
        return (1);
    }
    return (0);
}

void run_cd(char *args[], int argsc){
    static char previousbox[MAX_LINE];
    char currentbox[MAX_LINE];

    char *target;
    //step 1: decide where to go
    if (argsc == 1){
        target = getenv("HOME");
    } else if (strcmp(args[1], "-") == 0){
        if (previousbox[0] == '\0'){
            fprintf(stderr, "cd: OLDPWD not set\n");
            return;
        }
        target = previousbox; 
    } else {
         target = args[1];
    }
     
    //step 2: safety check, no home set
    if (target == NULL){
        fprintf(stderr, "cd: HOME not set\n");    
        return;
    }

    //step 3: remember where we were before moving
    getcwd(currentbox,MAX_LINE);

    //step 4: actually go there
    if (chdir(target) == -1){
        perror("cd");
        return;
    }

    //step 5: it worked, so where we were becomes previous
    strcpy(previousbox,currentbox);
}

///Launch related functions
void child(char *args[], int argsc)
{
    // the shell ignores Ctrl+C, and children inherit that: restore the default
    signal(SIGINT, SIG_DFL);
    
    // expand wildcards (*, ?, [...]) in every word into matching file names
    // glob() builds one combined argument list in g.gl_pathv
    glob_t g;
    int flags = GLOB_NOCHECK;   // no match: keep the word as it is, like bash

    // stop at the first NULL, not argsc: redirection leaves NULLs where the operators were
    for (int i = 0; args[i] != NULL; i++) {
        glob(args[i], flags, NULL, &g);
        flags = GLOB_NOCHECK | GLOB_APPEND;   // later words add to the same list
    }

    // run the program with the expanded list
    execvp(g.gl_pathv[0], g.gl_pathv);

    perror("execvp failed"); 
    exit(1);
}

void child_connect_pipes(int *out_pipe, int *in_pipe) {
    if (in_pipe != NULL) {
        // take input from pipe
        dup2(in_pipe[PIPE_READ], STDIN_FILENO);
        // close after reading
        close(in_pipe[PIPE_READ]);
    }
    // outputs to pipe write end
    if (out_pipe != NULL) {
        // close unused read end of output pipe
        close(out_pipe[PIPE_READ]);
        // write output to pipe
        dup2(out_pipe[PIPE_WRITE], STDOUT_FILENO);
        // close after writing
        close(out_pipe[PIPE_WRITE]);
    }
}

void parent_close_pipes(int *out_pipe, int *in_pipe) {
    // closes ends of pipe that will not be used by next child
    // keeps read end of output pipe open for next child (becomes read end of input_pipe next cycle)
    // in_pipe write end was closed in previous iteration, when in_pipe was out_pipe

    if (in_pipe != NULL) {
        close(in_pipe[PIPE_READ]);
    }
    if (out_pipe != NULL) {
        close(out_pipe[PIPE_WRITE]);
    }
}

void launch_program(char *args[], int argsc, int *out_pipe, int *in_pipe)
{
    // empty line: do nothing, so main loops back to a fresh prompt
    if (argsc == 0){
        // close pipe ends, or the next command in a pipeline never gets end of file
        parent_close_pipes(out_pipe, in_pipe);
        return;
    }
    
    // handle the exit command
    if (strcmp(args[ARG_PROGNAME], "exit") == 0) {
        exit(0);
    }


    int rc = fork();
    if (rc < 0) {
        fprintf(stderr, "fork failed\n");
        exit(1);
    } else if (rc == 0) {
        // child
        child_connect_pipes(out_pipe, in_pipe);
        child(args, argsc);
    } else {
        // parent    
        parent_close_pipes(out_pipe, in_pipe);
    }

}

void redirect_input(char* file) {
    // input comes from file, use read only flag
    int fd = open(file, O_RDONLY);

    // check for error
    if (fd < 0){
        perror(file);
        exit(1);
    }
    dup2(fd, STDIN_FILENO);
    close(fd);
}

void redirect_output(char* file, int append){
    // output goes to file, set correct flags
    // O_CREAT: create file if new
    // O_APPEND: append to file
    // O_TRUNC: empty the file if overwriting
    // 0644: set correct permissions
    int fd = open(file, O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC), 0644);
    
    // check for error
    if (fd < 0){
        perror(file);
        exit(1);
    }
    dup2(fd, STDOUT_FILENO);
    close(fd);
}

void launch_program_with_redirection(char* args[], int argsc, int *out_pipe, int *in_pipe) {
    // empty line: do nothing, so main loops back to a fresh prompt
    if (argsc == 0) {
        return;
    }

    // handle the exit command
    if (strcmp(args[ARG_PROGNAME], "exit") == 0) {
        exit(0);
    }

    char* in_file = NULL;       // file after <, or NULL if none
    char* out_file = NULL;      // file after > or  >>, or NULL if none
    int append = 0;             // 1 for >>, 0 for >
    
    for (int i = 0; i < argsc; i++) {
        int is_in = strcmp(args[i], "<") == 0;
        int is_out = strcmp(args[i], ">") == 0 || strcmp(args[i], ">>") == 0;

        if (is_in || is_out) {
            // error handling: operator with no file after it, e.g. "sort <"
            if (args[i + 1] == NULL) {
                fprintf(stderr, "error: no file given\n");
                parent_close_pipes(out_pipe, in_pipe);
                return;
            }

            if (is_in) {
                in_file = args[i + 1];
            } else {
                out_file = args[i + 1];
                append = strcmp(args[i], ">>") == 0;
            }
            args[i] = NULL; //remove redirection operator from args
        }
    }

    int rc = fork();
    if (rc < 0) {
        fprintf(stderr, "fork failed\n");
        exit(1);
    } else if (rc == 0) {
        // child
       child_connect_pipes(out_pipe, in_pipe);

       // redirection with files overrides pipes; both can apply at once
       if (in_file != NULL) {
        redirect_input(in_file);
       } 
       if (out_file != NULL){
        redirect_output(out_file, append);
       }

        // stdin / stdout now point at the file: run the program
        child(args, argsc);
    } else {
        // parent
        parent_close_pipes(out_pipe, in_pipe);
    }
};

void launch_program_with_pipes(char* piped_args[], int piped_argsc) {

        char *args[MAX_ARGS];   
        int argsc;
        int prev_fd[2], fd[2];
        // pointers to fd arrays
        int *in_pipe = NULL;
        int *out_pipe = NULL;
        // iterate through piped commands
        for (int i = 0; i < piped_argsc; i++) {
            // for each command before the last, create a new pipe
            if (i < piped_argsc - 1) {
                int rc = pipe(fd);
                out_pipe = fd;
                if (rc < 0) {
                    perror("pipe failed");
                    exit(EXIT_FAILURE);
                }
            } else {
                out_pipe = NULL;
            }

            // parse and launch piped commands normally
            // pass in input and output pipe
            if (is_subshell(piped_args[i])) { //subshell
                subshell_args(piped_args[i], args, &argsc);
                launch_program(args, argsc, out_pipe, in_pipe);
            } else if (command_with_redirection(piped_args[i])) {  /// Command with redirection
                parse_command(piped_args[i], args, &argsc);
                launch_program_with_redirection(args, argsc, out_pipe, in_pipe);
            }
            else {  /// Basic command
                parse_command(piped_args[i], args, &argsc);
               
                launch_program(args, argsc, out_pipe, in_pipe);
            }
            // current output pipe becomes next input pipe 
            if (i < piped_argsc - 1) {
                prev_fd[0] = fd[0];
                prev_fd[1] = fd[1];
                in_pipe = prev_fd;
            }
    }

    // reap all children
    for (int i = 0; i < piped_argsc; i++) {
        reap();
    }
}

void run_single_command(char line[]) {
     
    /// Stores pointers to command arguments.
    /// The first element of the array is the command name.
    char* args[MAX_ARGS];
    char* piped_args[MAX_ARGS];

    /// Stores the number of arguments
    int argsc;
    int piped_argsc;

    if (command_with_pipes(line)) {
        parse_command_with_delimiter(line, piped_args, &piped_argsc, "|");
        launch_program_with_pipes(piped_args, piped_argsc);

    } else if (is_subshell(line)) {
        subshell_args(line, args, &argsc);
        launch_program(args, argsc, NULL, NULL);
        reap();

    } else if (command_with_redirection(line)) {  /// Command with redirection
        parse_command(line, args, &argsc);
        launch_program_with_redirection(args, argsc, NULL, NULL);
        reap();
    } else {  /// Basic command
        parse_command(line, args, &argsc);
        if (is_cd(args, argsc)) {
            run_cd(args, argsc);
        } else {
            launch_program(args, argsc, NULL, NULL);
        }
        reap();
    }
}
void run_line(char line[]){
    if (!quotes_balanced(line)){
        fprintf(stderr, "s3: syntax error: unmatched quote\n");
        return;
    }
    if (!brackets_balanced(line)){
        fprintf(stderr, "s3: syntax error: unmatched bracket\n");
        return;
    }
    char* batched_args[MAX_ARGS];
        int batched_argsc;
        if (batched_command(line)) {
            parse_command_with_delimiter(line, batched_args, &batched_argsc, ";");
            for (int i = 0; i < batched_argsc; i++) {
                run_single_command(batched_args[i]);
            }
        } else {
            run_single_command(line);
        }
}
// returns 1 if s is empty / only spaces
int is_blank(char *s){
    for (int i = 0; s[i] != '\0'; i++){
        if (s[i] != ' '){
            return 0;
        }
    }
    return 1;
}

int is_subshell(char *s){
    int i = 0;
    while (s[i] == ' '){
        i++;
    }
    return s[i] == '(';
}

void subshell_args(char *s, char *args[], int *argsc){
    //step 1: find the opening bracket
    int i = 0;
    while (s[i] == ' '){
        i++;
    }
    char *inner = &s[i+1];

    //step 2: remove the closing bracket
    int j = strlen(s) - 1;
    while (j >= 0 && s[j] == ' '){
        j--;
    }
    if (j >= 0 && s[j] == ')'){
        s[j] = '\0';
    }
    // step 3: build the argument list
    args[0] = "/proc/self/exe";
    args[1] = inner;
    args[2] = NULL;
    *argsc = 2;
}

//returns 1 if every '(' has a matching ')' in the right order, 0 otherwise
int brackets_balanced(char *s){
    int depth = 0;
    int in_quotes = 0;
    for (int i = 0; s[i] != '\0'; i++){
        if (s[i] == '"'){
            in_quotes = !in_quotes;
        } else if (in_quotes){
            continue;
        } else if (s[i] == '('){
            depth ++;
        } else if (s[i] == ')'){
            depth --;
            if (depth < 0){
                return 0;
            }
        }
    }
    return depth == 0;
}

// returns 1 if character c appears outside double quotes, 0 otherwise
int has_unquoted(char *s, char c){
    int in_quotes = 0;
    for (int i = 0; s[i] != '\0'; i++){
        if (s[i] == '"'){
            in_quotes = !in_quotes;     // flip at every quote mark
        } else if (s[i] == c && !in_quotes){
            return 1;
        }
    }
    return 0;
}

// returns 1 if every " has a closing ", 0 otherwise
int quotes_balanced(char *s){
    int count = 0;
    for (int i = 0; s[i] != '\0'; i++){
        if (s[i] == '"'){
            count++;
        }
    }
    return count % 2 == 0;  // an even number of quotes means they all close
}