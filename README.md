# ⚙️ MLFQ Scheduler — OS Simulation Project

A Multilevel Feedback Queue (MLFQ) CPU Scheduling Simulator implemented in C as part of an Operating Systems assignment.

This project simulates how an operating system schedules processes using multiple priority queues, preemption, and dynamic process movement between queues.

---

## 🚀 Features

- Multilevel Feedback Queue (3-level scheduling)
- Preemptive CPU scheduling
- Dynamic priority adjustment (demotion & promotion)
- Anti-starvation mechanism (periodic promotion)
- Configurable time quantum per queue
- CPU idle time handling
- Gantt chart generation
- Turnaround Time & Waiting Time calculation

---

## ⚙️ Queue Structure

| Queue | Priority | Time Quantum |
|------|----------|--------------|
| Q1 | Highest | 2 |
| Q2 | Medium | 4 |
| Q3 | Lowest | FCFS (∞) |

All processes enter Q1 and move between queues based on execution behavior.

---

## 📥 Input Format

Input is read from a file named `processes.txt`.
<PID> <ArrivalTime> <BurstTime> <DisruptFlag>


### Example:

P1 0 10 0
P2 2 6 1
P3 4 8 0


| Field | Description |
|------|-------------|
| PID | Process ID |
| ArrivalTime | Time process enters system |
| BurstTime | CPU burst time required |
| DisruptFlag | 0 = reset quantum, 1 = keep remaining quantum |

---

## 🛠️ How to Compile & Run

```bash
gcc MLFQ_Scheduler.c -o MLFQ_Scheduler
./MLFQ_Scheduler