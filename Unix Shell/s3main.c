#include "s3.h"


int main(int argc, char* argv[]) {
    /// Stores the command line input
    char line[MAX_LINE];
    
    /// Subshell mode: run the command passed as an argument, then exit
    if (argc > 1){
        run_line(argv[1]);
        return 0;
    }
    
    // interactive shell: ignore Ctrl+C, so it only stops the running program
    signal(SIGINT, SIG_IGN);
    
    while (1) {
        read_command_line(line);
        run_line(line);  
    }

    return 0;
}
