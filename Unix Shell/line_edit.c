#include "s3.h"

static char history[HISTORY_MAX][MAX_LINE];
static char draft[MAX_LINE];
static int history_ptr = 0;
static int history_len = 0;
static struct termios original_termios;

// raw mode: keys arrive one at a time and are not echoed
// turns off canonical mode and echo, so each key can be handled individually

static void enable_raw_mode() {
    struct termios raw;
    tcgetattr(STDIN_FILENO, &original_termios);  // save current settings
    raw = original_termios;                      // copy, then modify the copy
    raw.c_lflag &= ~(ICANON | ECHO);    // no line buffering, no auto-echo
    raw.c_cc[VMIN] = 1;                 // read() returns after 1 byte
    raw.c_cc[VTIME] = 0;                // no timeout
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}



static void disable_raw_mode() {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &original_termios);
}

static void redraw(char line[], int cursor, int len) {
    char shell_prompt[MAX_PROMPT_LEN];

    construct_shell_prompt(shell_prompt);

    printf("\r");
    printf("\033[K");
    printf("%s", shell_prompt);

    printf("%s", line);
    if (len-cursor > 0) printf("\033[%dD", len-cursor);
    fflush(stdout);
}

static void replace_line(char line[], const char new_line[], int *len, int *cursor) {
    strcpy(line, new_line);
    *len = strlen(line);
    *cursor = *len;
}

static int list_matches(const char dir_path[], const char prefix[], char matches[][256], int match_is_dir[]) {
    DIR *dir = opendir(dir_path);
    
    if (dir == NULL) {
        perror(dir_path);
        return 0;
    }

    size_t prefix_len = strlen(prefix);
    struct dirent *entry;
   
    int match_ctr = 0;
    while ((entry = readdir(dir)) != NULL) {
        const char *name = entry->d_name;

        // check for match, skipping hidden files
        if (strncmp(name, prefix, prefix_len) == 0 && strcmp(name, ".") != 0 &&
            strcmp(name, "..") != 0) {
 
            if (match_ctr < MAX_MATCHES) {
                strcpy(matches[match_ctr], name);

                // build full path to check if it is a directory
                char full_path[1024];
                snprintf(full_path, sizeof full_path, "%s/%s", dir_path, name);

                struct stat st;
                int is_dir = (stat(full_path, &st) == 0 && S_ISDIR(st.st_mode));

                match_is_dir[match_ctr] = is_dir;
               
            }
            // keep counting to get real number of matches
            match_ctr++;
        }
    }

    closedir(dir);
    return match_ctr;
}

/// Reads one line into `line`. Returns 1 on success, 0 on end of input.
int read_line_edited(const char prompt[], char line[]) {

    // keyboard input saved to c
    char c;

    printf("%s", prompt);
    fflush(stdout);
    enable_raw_mode();


    int len = 0;
    int cursor = 0;
    int done = 0;
    int last_key_tab = 0;
    history_ptr = history_len;

    line[0] = '\0';

    while (!done && read(STDIN_FILENO, &c, 1) == 1) {
        int lendiff = len - cursor + 1;

        
        if (c >= 32 && c <= 126) {
            // print char as per normal
            // handle max line buffer case
            if (len < MAX_LINE - 1) {
                // add to line
                // shift everything after cursor right by one
                memmove(&line[cursor + 1], &line[cursor], lendiff);
                line[cursor] = c;

                len++;
                cursor++;
            } else {
                fprintf(stderr, "line too long\n");
            }
            
        } else {
            switch (c)
            {
            case KEY_ENTER:
                // on enter, exit loop and allow command to be parsed
                done = 1;       
                printf("\n");
                
                // save current command to history
                // do not save empty lines or exact repeats
                if (line[0] != '\0' && (history_len == 0 || strcmp(line, history[history_len - 1]) != 0)) {

                    // if full, shift up and decrement len by one (remove oldest entry)
                    if (history_len > HISTORY_MAX - 1) {
                        // drop oldest entry, update with newest
                        memmove(&history[0], &history[1], (history_len - 1) * MAX_LINE);
                        history_len--;
                    }

                    strcpy(history[history_len++], line);
                }

                break;
            
            case KEY_BACKSPACE:
                if (cursor > 0) {
                    // shift everything after cursor to the left
                    memmove(&line[cursor-1], &line[cursor], lendiff);
                    
                    len--;
                    cursor--;
                }
                break;

            case KEY_TAB:
                // automatic completion
                
                int ptr = cursor - 1;

                // search for last non-space character before word
                while (ptr >= 0 && line[ptr] != ' ') {
                    ptr--;
                }

                char *dir_name;
                if (ptr > 0 && line[ptr-1] != '|' && line[ptr-1] != ';' && line[ptr-1] != '(') {
                    // completes file names only, not commands
                    char word[MAX_LINE];

                    // copy word from after space to cursor
                    int word_len = cursor - ptr - 1;
                    // slice between cursor and nearest space
                    memcpy(word, &line[ptr+1], word_len);
                    word[word_len] = '\0';
                    
                    // if target contains directory, search directory
                    // get position of '/' from end
                    char* slash = strrchr(word, '/');
                    const char* dir_name;
                    char* prefix; 
                    if (slash == NULL) {
                        dir_name = ".";
                        prefix = word;
                    } else if (slash == word) { // eg /txt
                        dir_name = "/";
                        prefix = slash + 1;
                    } else {                    // eg txt/phrases
                        *slash = '\0';
                        dir_name = word;
                        prefix = slash + 1;
                    }

                    char matches[MAX_MATCHES][256];
                    int match_is_dir[MAX_MATCHES];
                    int match_ctr = list_matches(dir_name, prefix, matches, match_is_dir);
                    int real_matches = 0;
                    if (match_ctr > MAX_MATCHES) {
                        real_matches = match_ctr;
                        match_ctr = MAX_MATCHES;
                    }
                    int prefix_len = strlen(prefix);
                    int fill_size;
                    if (match_ctr > 0) {

                        if (match_ctr == 1) {
                            // only 1 match, fill it

                            int match_len = strlen(matches[0]);
                            fill_size = match_len - prefix_len;
                            if (match_is_dir[0]) {
                                matches[0][match_len] = '/';
                                fill_size += 1;
                            } else {
                                // leaving trailing space for files, following bash convention
                                matches[0][match_len] = ' ';
                                fill_size += 1;
                            }


                        } else if (real_matches == 0) {
                            // more than 1 match, find longest common prefix
                            // only do this if less than max matches
                            int common_len = 0;

                            // find shortest match len
                            int shortest_len = MAX_LINE;
                            for (int i = 0; i < match_ctr; i++) {
                                int tmp_len = strlen(matches[i]);
                                if (tmp_len < shortest_len) shortest_len = tmp_len;
                            }
                            int done = 0;
                            while (common_len < shortest_len && !done) {
                                for (int i = 0; i < match_ctr - 1; i++) {
                                    if (matches[i][common_len] !=
                                        matches[i + 1][common_len]) {
                                        done = 1;
                                    }
                                }
                                if (!done) common_len++;
                            }
                            fill_size = common_len - prefix_len;
                        }
                        if (fill_size) {
                            // autofill
                            if (len + fill_size < MAX_LINE) {
                                memmove(&line[cursor + fill_size],
                                        &line[cursor], len - cursor + 1);
                                memcpy(&line[cursor], matches[0] + prefix_len,
                                    fill_size);
                                cursor += fill_size;
                                len += fill_size;
                            }

                        } else if (match_ctr > 1 &&
                                   last_key_tab) {
                            // if ambiguous, only display after second tab
                            printf("\n");
                            for (int i = 0; i < match_ctr; i++) {
                                printf("%s", matches[i]);
                                if (match_is_dir[i]) printf("/");

                                printf("\t");
                            }
                            if (real_matches) {
                                printf("\n%d out of %d matches shown", MAX_MATCHES, real_matches);
                            }

                            printf("\n");
                        }
                    }
                }
               
                break;

            case KEY_ESCAPE:
                read(STDIN_FILENO, &c, 1);
                if (c == '[') {
                    read(STDIN_FILENO, &c, 1);
                    switch(c) {
                        case KEY_LEFT:
                            if (cursor > 0) cursor--;
                            break;
                        case KEY_RIGHT:
                            if (cursor < len) cursor++;
                            break;
                        case KEY_UP:
                            if (history_ptr == history_len) {
                                // save current half typed line to history
                                strcpy(draft, line);
                            }

                            if (history_ptr > 0) {
                                history_ptr--;
                                replace_line(line, history[history_ptr], &len, &cursor);
                            }

                            break;
                        case KEY_DOWN:

                            if (history_ptr < history_len) {
                                history_ptr++;

                                if (history_ptr >= history_len) {
                                    // scrolling past latest entry gives draft
                                    replace_line(line, draft, &len, &cursor);
                                } else {
                                    // otherwise gives history
                                    replace_line(line, history[history_ptr],
                                                 &len, &cursor);
                                }
                            } 
                                
                            break;
                        case KEY_DELETE_1:
                            read(STDIN_FILENO, &c, 1);
                            if (c == KEY_DELETE_2) {

                                if (cursor < len) {
                                    // delete char at cursor position
                                    // shift everything after cursor to the left
                                    memmove(&line[cursor], &line[cursor+1],
                                            len - cursor);
                                    len--;
                                    
                                }
                               
                            }
                            break;
                    }
                } else {
                    break;
                }                  

                break;

                default:
                break;
            }
            
        }
        

        last_key_tab = c == KEY_TAB;
        if (!done) {
            redraw(line, cursor, len);
        }
            
    }

    disable_raw_mode();
    return done;
    
}