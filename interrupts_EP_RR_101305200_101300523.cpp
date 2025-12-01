/**
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 * @brief template main.cpp file for Assignment 3 Part 1 of SYSC4001
 * 
 */

#include<interrupts_101305200_101300523.hpp>
#define qslice 100

void CombinationScheduler(std::vector<PCB> &ready_queue) {
    // Stable sort ensures that if priorities are equal, the one that was there first stays first (RR behavior)
    std::stable_sort(ready_queue.begin(), ready_queue.end(), [](const PCB &a, const PCB &b) {
        return a.priority > b.priority; //Sort by Priority 
    });
}

std::tuple<std::string, std::string> run_simulation(std::vector<PCB> list_processes) {

    std::vector<PCB> ready_queue;
    std::vector<PCB> wait_queue;
    std::vector<PCB> job_list;

    for(auto p : list_processes) {
        job_list.push_back(p);
    }

    unsigned int current_t = 0;
    PCB running;
    idle_CPU(running);
    int time_slice = 0; 

    std::string execution_status = print_exec_header();
    std::string memlog = "Memory Log (Bonus):\n";

    while(!all_process_terminated(job_list)) {

        // arrivals
        for(auto &process : job_list) {
            if(process.arrival_time == current_t && process.state == NOT_ASSIGNED) {
                if(assign_memory(process)) {
                    process.state = READY;
                    ready_queue.push_back(process);
                    execution_status += print_exec_status(current_t, process.PID, NEW, READY);
                    
                }
            }
        }

        // running process
        if (running.PID != -1) {
            
            // Check if there is anyone in the Ready Queue with a higher priority
            bool preempt = false;
            for(const auto &p : ready_queue) {
                if(p.priority < running.priority) { //maller number = Better priority
                    preempt = true;
                    break;
                }
            }

            if(preempt) {
                //Log Overhead
                auto [overhead_log, new_time] = intr_boilerplate(current_t, 0, 3);
                execution_status += overhead_log;
                current_t = new_time;

                //Move running process back to READY queue
                running.state = READY;
                ready_queue.push_back(running);
                
                //Log State Change, Clear CPU
                execution_status += print_exec_status(current_t, 
                    running.PID, RUNNING, READY);
                sync_queue(job_list, running);
                idle_CPU(running);
                time_slice = 0;
                
                
            }
            else {
                // Normal Execution Logic
                running.remaining_time--;
                running.io_timer--;
                time_slice++;

                if (running.remaining_time == 0) {
                    auto [overhead_log, new_time] = intr_boilerplate(current_t,
                         1, 3);
                    execution_status += overhead_log;
                    current_t = new_time;
                    terminate_process(running, 
                        job_list);
                    execution_status += print_exec_status(current_t, running.PID, RUNNING, TERMINATED);
                    idle_CPU(running);
                    time_slice = 0;
                }
                else if (running.io_timer == 0) {
                    auto [overhead_log, new_time] = intr_boilerplate(current_t, 2, 3);
                    execution_status += overhead_log;
                    current_t = new_time;
                    running.state = WAITING;
                    wait_queue.push_back(running);
                    running.io_timer = running.io_freq;
                    execution_status += print_exec_status(current_t, running.PID, RUNNING, WAITING);
                    sync_queue(job_list, running); 
                    idle_CPU(running);
                    time_slice = 0;
                }
                // Time Quantum Preemption, if prios the same
                else if (time_slice == qslice) {
                    auto [overhead_log, new_time] = intr_boilerplate(current_t, 0, 3);
                    execution_status += overhead_log;
                    current_t = new_time;
                    running.state = READY;
                    ready_queue.push_back(running);
                    execution_status += print_exec_status(current_t, running.PID, RUNNING, READY);
                    sync_queue(job_list, running);
                    idle_CPU(running);
                    time_slice = 0;
                }
            }
        }

        // waiting queue
        for (int i = 0; i < wait_queue.size(); i++) {
            wait_queue[i].io_duration--;
            if (wait_queue[i].io_duration == 0) {
                PCB p = wait_queue[i];
                for(auto &orig : job_list) { if(orig.PID == p.PID) p.io_duration = orig.io_duration; }
                p.state = READY;
                ready_queue.push_back(p);
                execution_status += print_exec_status(current_t, p.PID, WAITING, READY);
                sync_queue(job_list, p);
                wait_queue.erase(wait_queue.begin() + i);
                i--;
            }
        }

        // schedular
        if (running.PID == -1 && !ready_queue.empty()) {
            CombinationScheduler(ready_queue); // Sort by Priority + Stable Sort for RR
            
            auto [overhead_log, new_time] = intr_boilerplate(current_t, 0, 3);
            execution_status += overhead_log;
            current_t = new_time;

            run_process(running, job_list, ready_queue, current_t);
            execution_status += print_exec_status(current_t, running.PID, READY, RUNNING);
            time_slice = 0;
        }

        current_t++;
    }
    
    execution_status += print_exec_footer();
    return std::make_tuple(execution_status, memlog);
}


int main(int argc, char** argv) {

    //Get the input file from the user
    if(argc != 2) {
        std::cout << "ERROR!\nExpected 1 argument, received " << argc - 1 << std::endl;
        std::cout << "To run the program, do: ./interrutps <your_input_file.txt>" << std::endl;
        return -1;
    }

    //Open the input file
    auto file_name = argv[1];
    std::ifstream input_file;
    input_file.open(file_name);

    // make sure that that the file actually opens
    if (!input_file.is_open()) {
        std::cerr << "Error: Unable to open file: " << file_name << std::endl;
        return -1;
    }

    //Parse the entire input file and populate a vector of PCBs.
    //To do so, the add_process() helper function is used (see include file).
    std::string line;
    std::vector<PCB> list_process;
    while(std::getline(input_file, line)) {
        auto input_tokens = split_delim(line, ", ");
        auto new_process = add_process(input_tokens);
        list_process.push_back(new_process);
    }
    input_file.close();

    auto [exec, memory] = run_simulation(list_process); 

    write_output(exec, "execution.txt");
    write_output(memory, "memlog.txt");

    return 0;
}