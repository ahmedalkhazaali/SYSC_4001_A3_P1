/**
 * @file interrupts.cpp
 * @author Sasisekhar Govind
 * @brief template main.cpp file for Assignment 3 Part 1 of SYSC4001
 * 
 */

#include<interrupts_101305200_101300523.hpp>

void PriorityScheduler(std::vector<PCB> &ready_queue) {
    std::sort(ready_queue.begin(), ready_queue.end(), [](const PCB &a, const PCB &b) {
        return a.priority > b.priority;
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

    std::string execution_status = print_exec_header();
    std::string memlog = "Memory Log (Bonus):\n"; 

    while(!all_process_terminated(job_list)) {

        //  arrivals
        for(auto &process : job_list) {
            if(process.arrival_time <= current_t && process.state == NOT_ASSIGNED) {
                if(assign_memory(process)) {
                    process.state = READY;
                    ready_queue.push_back(process);
                    execution_status += print_exec_status(current_t, process.PID, NEW, READY);

                    // Bonus Memory Log
                    int total_used = 0;
                    int total_free = 0;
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
                    memlog += "Time " + std::to_string(current_t) + ": Used=" + std::to_string(total_used) + 
                                  "Mb, Free=" + std::to_string(total_free) + "Mb." + partitions_state + "\n";
                }
            }
        }

        //Running
        if (running.PID != -1) {
            running.remaining_time--;
            running.io_timer--;

            if (running.remaining_time == 0) {
                // terminate (Simulate Interrupt Overhead)
                auto [overhead_log, new_time] = intr_boilerplate(current_t, 1, 3); // 1=Exit Vector, 3=Context Save Time
                execution_status += overhead_log;
                current_t = new_time; // Jump time forward

                terminate_process(running, job_list);
                execution_status += print_exec_status(current_t, 
                    running.PID, RUNNING, TERMINATED);
                idle_CPU(running);
            }
            else if (running.io_timer == 0) {
                // I/o (Simulate Interrupt Overhead)
                auto [overhead_log, new_time] = intr_boilerplate(current_t, 
                    2, 3); // 2=I/O Vector
                execution_status += overhead_log;
                current_t = new_time;

                running.state = WAITING;
                wait_queue.push_back(running);
                running.io_timer = running.io_freq; 
                
                execution_status += print_exec_status(current_t
                    , running.PID, RUNNING, WAITING);
                sync_queue(job_list, running); 
                idle_CPU(running);
            }
        }

        //wait queue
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

        //schedular
        if (running.PID == -1 && !ready_queue.empty()) {
            PriorityScheduler(ready_queue);
            
            //context switching, Simulate Overhead from assignment one 
            auto [overhead_log, new_time] = intr_boilerplate(current_t, 0, 3);
            execution_status += overhead_log;
            current_t = new_time;

            run_process(running, job_list, ready_queue, current_t);
            execution_status += print_exec_status(current_t, running.PID, READY, RUNNING);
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
    write_output(memory, "memlog.txt");

    return 0;
}