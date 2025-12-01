/**
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 * @brief template main.cpp file for Assignment 3 Part 1 of SYSC4001
 * 
 */

#include<interrupts_101305200_101300523.hpp>
#define qslice 100

//No sorting required because new arrivals/preempted processes are added to the back.
void RoundRobinScheduler(std::vector<PCB> &ready_queue) {
}

std::tuple<std::string, std::string> run_simulation(std::vector<PCB> list_processes) {

    std::vector<PCB> ready_queue;
    std::vector<PCB> wait_queue;
    std::vector<PCB> job_list;

    for(auto p : list_processes) {
        job_list.push_back(p);
    }

    unsigned int current_time = 0;
    PCB running;
    idle_CPU(running);

   // Track how long the current process has held the CPU
    int time_slice = 0; 

    std::string execution_status = print_exec_header();
    std::string memory_log = "Memory Log (Bonus):\n";

    while(!all_process_terminated(job_list)) {

        //arrivals
        for(auto &process : job_list) {
            if(process.arrival_time <= current_time && process.state == NOT_ASSIGNED) {
                if(assign_memory(process)) {
                    process.state = READY;
                    ready_queue.push_back(process);
                    execution_status += print_exec_status(current_time, process.PID, NEW, READY);

                    //Memory Log Logic (Same as EP)
                    int total_used = 0, total_free = 0;
                    std::string partitions_state = "";
                    for(int i=0; i<6; i++) {
                        if(memory_paritions[i].occupied != -1) {
                            total_used += memory_paritions[i].size;
                            partitions_state += " [P" + std::to_string(i+1) + ":Used]";
                        } else {
                            total_free += memory_paritions[i].size;
                            partitions_state += " [P" + std::to_string(i+1) + ":Free]";
                        }
                    }
                    memory_log += "Time " + std::to_string(current_time) + ": Used=" + std::to_string(total_used) + 
                                  "Mb, Free=" + std::to_string(total_free) + "Mb." + partitions_state + "\n";
                }
            }
        }

        //process running
        if (running.PID != -1) {
            running.remaining_time--;
            running.io_timer--;
            time_slice++; // Increment the time slice counter

            //Process Terminated
            if (running.remaining_time == 0) {
                auto [overhead_log, new_time] = intr_boilerplate(current_time, 1, 3); 
                execution_status += overhead_log;
                current_time = new_time;

                terminate_process(running, job_list);
                execution_status += print_exec_status(current_time, running.PID, RUNNING, TERMINATED);
                idle_CPU(running);
                time_slice = 0; // Reset slice
            }
            //I/O Request
            else if (running.io_timer == 0) {
                auto [overhead_log, new_time] = intr_boilerplate(current_time, 2, 3);
                execution_status += overhead_log;
                current_time = new_time;

                running.state = WAITING;
                wait_queue.push_back(running);
                running.io_timer = running.io_freq;
                
                execution_status += print_exec_status(current_time, running.PID, RUNNING, WAITING);
                sync_queue(job_list, running); 
                idle_CPU(running);
                time_slice = 0; //Reset slice
            }
            //Time Quantum Expired 
            else if (time_slice == qslice) {
                auto [overhead_log, new_time] = intr_boilerplate(current_time, 0, 3); // Scheduler overhead
                execution_status += overhead_log;
                current_time = new_time;

                running.state = READY;
                ready_queue.push_back(running); //Move to back of line
                
                execution_status += print_exec_status(current_time, running.PID, RUNNING, READY);
                sync_queue(job_list, running);
                idle_CPU(running);
                time_slice = 0; //Reset slice
            }
        }

        //waiting queue
        for (int i = 0; i < wait_queue.size(); i++) {
            wait_queue[i].io_duration--;
            if (wait_queue[i].io_duration == 0) {
                PCB p = wait_queue[i];
                for(auto &orig : job_list) { if(orig.PID == p.PID) p.io_duration = orig.io_duration; }

                p.state = READY;
                ready_queue.push_back(p);
                execution_status += print_exec_status(current_time, p.PID, WAITING, READY);
                sync_queue(job_list, p);
                wait_queue.erase(wait_queue.begin() + i);
                i--;
            }
        }

        //schedular
        if (running.PID == -1 && !ready_queue.empty()) {
            RoundRobinScheduler(ready_queue); // Effectively does nothing, just for structure
            
            auto [overhead_log, new_time] = intr_boilerplate(current_time, 0, 3);
            execution_status += overhead_log;
            current_time = new_time;

            run_process(running, job_list, ready_queue, current_time);
            execution_status += print_exec_status(current_time, running.PID, READY, RUNNING);
            time_slice = 0; //Ensure slice starts fresh for new process
        }

        current_time++;
    }
    
    execution_status += print_exec_footer();
    return std::make_tuple(execution_status, memory_log);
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

    //Ensure that the file actually opens
    if (!input_file.is_open()) {
        std::cerr << "Error: Unable to open file: " << file_name << std::endl;
        return -1;
    }

    //Parse the entire input file and populate a vector of PCBs.
    std::string line;
    std::vector<PCB> list_process;
    while(std::getline(input_file, line)) {
        // Skip empty lines or lines with only whitespace
        if(line.empty() || line.find_first_not_of(" \t\r\n") == std::string::npos) continue;

        auto input_tokens = split_delim(line, ", ");
        
        // Ensure the line has enough data columns (at least 6)
        if(input_tokens.size() < 6) continue;

        auto new_process = add_process(input_tokens);
        list_process.push_back(new_process);
    }
    input_file.close();

    //With the list of processes, run the simulation
    auto [exec, memory] = run_simulation(list_process);

    write_output(exec, "execution.txt");
    write_output(memory, "memory_log.txt");

    return 0;
}