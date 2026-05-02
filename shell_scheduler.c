#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <stdbool.h>
#include <ctype.h>

#define MAX_CMD_LEN 256
#define MAX_ARGS 10
#define MAX_PROCS 100

// Struct to represent a process
typedef struct {
    char command[MAX_CMD_LEN];
    char *args[MAX_ARGS];
    int burst_time;
    int remaining_time;
    int arrival_order;
    int waiting_time;
    int turnaround_time;
    int completion_time;
    bool is_completed;
} Process;

// Global queue for processes
Process queue[MAX_PROCS];
int process_count = 0;

// Scheduling algorithms
typedef enum { FCFS, SJF, RR } SchedAlgo;
SchedAlgo current_algo = FCFS;
int rr_quantum = 2;

// Struct to represent a Gantt chart record
typedef struct {
    int pid; // process index in queue
    int start_time;
    int end_time;
} GanttRecord;

GanttRecord gantt[1000];
int gantt_count = 0;

// Removes trailing whitespaces from a string
void trim_trailing_whitespace(char *str) {
    int len = strlen(str);
    while(len > 0 && isspace(str[len-1])) {
        str[len-1] = '\0';
        len--;
    }
}

// Adds a command to the ready queue
void add_command(char *input) {
    // Format: add <command> <burst_time>
    char *last_space = strrchr(input, ' ');
    if (!last_space || last_space <= input + 3) {
        printf("Invalid add command format. Use: add <command> <burst_time>\n");
        return;
    }
    
    int burst_time = atoi(last_space + 1);
    
    char cmd_str[MAX_CMD_LEN];
    int cmd_len = last_space - (input + 4);
    strncpy(cmd_str, input + 4, cmd_len);
    cmd_str[cmd_len] = '\0';
    trim_trailing_whitespace(cmd_str);
    
    if (process_count >= MAX_PROCS) {
        printf("Queue is full.\n");
        return;
    }
    
    Process *p = &queue[process_count];
    strcpy(p->command, cmd_str);
    p->burst_time = burst_time;
    p->arrival_order = process_count;
    
    // Parse arguments for execvp
    char *token = strtok(cmd_str, " ");
    int i = 0;
    while (token != NULL && i < MAX_ARGS - 1) {
        p->args[i++] = strdup(token);
        token = strtok(NULL, " ");
    }
    p->args[i] = NULL;
    
    process_count++;
    printf("Added to queue: %s (Burst time: %d)\n", p->command, p->burst_time);
}

// Resets simulation metrics for a new run
void reset_simulation() {
    for (int i = 0; i < process_count; i++) {
        queue[i].remaining_time = queue[i].burst_time;
        queue[i].waiting_time = 0;
        queue[i].turnaround_time = 0;
        queue[i].completion_time = 0;
        queue[i].is_completed = false;
    }
    gantt_count = 0;
}

// Prints the Gantt chart for the execution
void print_gantt() {
    if (gantt_count == 0) return;
    
    printf("\n--- Gantt Chart ---\n");
    for (int i = 0; i < gantt_count; i++) {
        printf("|   P%-2d  ", gantt[i].pid + 1); // 9 chars total
    }
    printf("|\n");
    
    printf("%-9d", gantt[0].start_time);
    for (int i = 0; i < gantt_count; i++) {
        printf("%-9d", gantt[i].end_time);
    }
    printf("\n");
}

// Prints waiting and turnaround time statistics
void print_stats() {
    if (process_count == 0) return;
    
    printf("\n--- Process Execution Stats ---\n");
    printf("Process\t\tBurst\tWaiting\tTurnaround\n");
    float total_wait = 0, total_ta = 0;
    for (int i = 0; i < process_count; i++) {
        printf("P%d (%s)\t\t%d\t%d\t%d\n", 
            i + 1, 
            queue[i].command, 
            queue[i].burst_time, 
            queue[i].waiting_time, 
            queue[i].turnaround_time);
        total_wait += queue[i].waiting_time;
        total_ta += queue[i].turnaround_time;
    }
    printf("\nAverage Waiting Time: %.2f\n", total_wait / process_count);
    printf("Average Turnaround Time: %.2f\n\n", total_ta / process_count);
}

// Executes the processes in the order they completed in simulation
void execute_processes() {
    printf("--- Executing Commands ---\n");
    
    // Sort execution order by completion time
    int exec_order[MAX_PROCS];
    for (int i = 0; i < process_count; i++) exec_order[i] = i;
    
    for (int i = 0; i < process_count - 1; i++) {
        for (int j = i + 1; j < process_count; j++) {
            if (queue[exec_order[i]].completion_time > queue[exec_order[j]].completion_time) {
                int temp = exec_order[i];
                exec_order[i] = exec_order[j];
                exec_order[j] = temp;
            }
        }
    }

    // Execute using fork and execvp
    for (int i = 0; i < process_count; i++) {
        int p_idx = exec_order[i];
        printf("\n>>> Executing P%d: %s\n", p_idx + 1, queue[p_idx].command);
        
        pid_t pid = fork();
        if (pid < 0) {
            perror("Fork failed");
        } else if (pid == 0) {
            execvp(queue[p_idx].args[0], queue[p_idx].args);
            perror("Execvp failed"); // Only reached if execvp fails
            exit(1);
        } else {
            // Wait for synchronization
            wait(NULL);
        }
    }
    printf("\nAll scheduled commands executed.\n");
    
    // Clean up allocated memory
    for (int i = 0; i < process_count; i++) {
        for (int j = 0; queue[i].args[j] != NULL; j++) {
            free(queue[i].args[j]);
        }
    }
    process_count = 0;
}

// First Come First Serve scheduling simulation
void simulate_fcfs() {
    int current_time = 0;
    for (int i = 0; i < process_count; i++) {
        gantt[gantt_count].pid = i;
        gantt[gantt_count].start_time = current_time;
        
        current_time += queue[i].burst_time;
        
        gantt[gantt_count].end_time = current_time;
        gantt_count++;
        
        queue[i].completion_time = current_time;
        queue[i].turnaround_time = queue[i].completion_time; // Arrival time is assumed 0
        queue[i].waiting_time = queue[i].turnaround_time - queue[i].burst_time;
    }
}

// Shortest Job First scheduling simulation
void simulate_sjf() {
    int current_time = 0;
    int completed = 0;
    
    while (completed < process_count) {
        int shortest_idx = -1;
        int min_burst = 999999;
        
        for (int i = 0; i < process_count; i++) {
            if (!queue[i].is_completed && queue[i].burst_time < min_burst) {
                min_burst = queue[i].burst_time;
                shortest_idx = i;
            }
        }
        
        if (shortest_idx != -1) {
            gantt[gantt_count].pid = shortest_idx;
            gantt[gantt_count].start_time = current_time;
            
            current_time += queue[shortest_idx].burst_time;
            
            gantt[gantt_count].end_time = current_time;
            gantt_count++;
            
            queue[shortest_idx].is_completed = true;
            queue[shortest_idx].completion_time = current_time;
            queue[shortest_idx].turnaround_time = queue[shortest_idx].completion_time;
            queue[shortest_idx].waiting_time = queue[shortest_idx].turnaround_time - queue[shortest_idx].burst_time;
            
            completed++;
        }
    }
}

// Round Robin scheduling simulation
void simulate_rr() {
    int current_time = 0;
    int completed = 0;
    
    while (completed < process_count) {
        bool idle = true;
        for (int i = 0; i < process_count; i++) {
            if (queue[i].remaining_time > 0) {
                idle = false;
                gantt[gantt_count].pid = i;
                gantt[gantt_count].start_time = current_time;
                
                int run_time = queue[i].remaining_time > rr_quantum ? rr_quantum : queue[i].remaining_time;
                queue[i].remaining_time -= run_time;
                current_time += run_time;
                
                gantt[gantt_count].end_time = current_time;
                gantt_count++;
                
                if (queue[i].remaining_time == 0) {
                    completed++;
                    queue[i].is_completed = true;
                    queue[i].completion_time = current_time;
                    queue[i].turnaround_time = queue[i].completion_time;
                    queue[i].waiting_time = queue[i].turnaround_time - queue[i].burst_time;
                }
            }
        }
        if (idle) break;
    }
}

// Main handler for the "run" command
void handle_run() {
    if (process_count == 0) {
        printf("No commands in queue to run.\n");
        return;
    }
    
    reset_simulation();
    
    if (current_algo == FCFS) {
        printf("\nSimulating FCFS Scheduling...\n");
        simulate_fcfs();
    } else if (current_algo == SJF) {
        printf("\nSimulating SJF Scheduling...\n");
        simulate_sjf();
    } else if (current_algo == RR) {
        printf("\nSimulating Round Robin Scheduling (Quantum: %d)...\n", rr_quantum);
        simulate_rr();
    }
    
    print_gantt();
    print_stats();
    execute_processes();
}

int main() {
    char input[MAX_CMD_LEN];
    printf("=======================================\n");
    printf("   Mini Shell & Scheduler Simulator   \n");
    printf("=======================================\n");
    printf("Commands available:\n");
    printf("  cd <dir>\n");
    printf("  exit\n");
    printf("  add <command> <burst_time>\n");
    printf("  schedule fcfs | sjf | rr <quantum>\n");
    printf("  run\n");
    printf("  <any regular shell command>\n");
    printf("=======================================\n\n");
    
    while (1) {
        printf("shell> ");
        if (!fgets(input, MAX_CMD_LEN, stdin)) break;
        
        input[strcspn(input, "\n")] = 0;
        trim_trailing_whitespace(input);
        
        if (strlen(input) == 0) continue;
        
        if (strncmp(input, "exit", 4) == 0 && (input[4] == '\0' || isspace(input[4]))) {
            break;
        } else if (strncmp(input, "cd ", 3) == 0) {
            char *dir = input + 3;
            // Handle cd to home directory if just "cd" or empty dir
            while (isspace(*dir)) dir++;
            if (strlen(dir) == 0) {
                printf("cd: missing argument\n");
            } else if (chdir(dir) != 0) {
                perror("cd failed");
            }
        } else if (strncmp(input, "add ", 4) == 0) {
            add_command(input);
        } else if (strncmp(input, "schedule ", 9) == 0) {
            char *algo = input + 9;
            while (isspace(*algo)) algo++;
            
            if (strncmp(algo, "fcfs", 4) == 0) {
                current_algo = FCFS;
                printf("Scheduling algorithm set to FCFS.\n");
            } else if (strncmp(algo, "sjf", 3) == 0) {
                current_algo = SJF;
                printf("Scheduling algorithm set to SJF.\n");
            } else if (strncmp(algo, "rr", 2) == 0) {
                current_algo = RR;
                char *quantum_str = algo + 2;
                while (isspace(*quantum_str)) quantum_str++;
                if (strlen(quantum_str) > 0) {
                    rr_quantum = atoi(quantum_str);
                    if (rr_quantum <= 0) rr_quantum = 2; // Default fallback
                }
                printf("Scheduling algorithm set to Round Robin with quantum %d.\n", rr_quantum);
            } else {
                printf("Unknown scheduling algorithm. Use fcfs, sjf, or rr <quantum>.\n");
            }
        } else if (strcmp(input, "run") == 0) {
            handle_run();
        } else {
            // Direct execution of single shell command using fork/execvp
            pid_t pid = fork();
            if (pid == 0) {
                char *args[MAX_ARGS];
                char *token = strtok(input, " ");
                int i = 0;
                while (token != NULL && i < MAX_ARGS - 1) {
                    args[i++] = strdup(token);
                    token = strtok(NULL, " ");
                }
                args[i] = NULL;
                execvp(args[0], args);
                perror("Command not found");
                exit(1);
            } else if (pid > 0) {
                wait(NULL); // Wait for the executed command to finish
            } else {
                perror("Fork failed");
            }
        }
    }
    
    printf("Exiting shell...\n");
    return 0;
}
