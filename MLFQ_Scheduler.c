#include <stdio.h>

#define MAX_PROC   50
#define MAX_GANTT  10000
#define Q1_TQ  2
#define Q2_TQ  4
#define Q3_TQ  999999    // FCFS so basically no limit

// holds all info about one process
struct Process
{
	char pid[16];
	int arrival;
	int burst_total;
	int dis_flag;    // 0 = reset quantum on re-entry, 1 = keep leftover quantum
	int remaining;   // how much CPU time still needed
	int cur_queue;   // which queue is it sitting in right now (0 = not queued yet)
	int tq_remain;   // how much of current quantum is still available
	int interrupts;  // total number of times it got kicked out mid-execution
	int finish_time;
	int finished;    //flag
};

//the circular queue avoids shifting elements like that in arrays
struct Queue 
{
	int items[MAX_PROC * 100];
	int front;
	int back;
	int count;
	int cap;
};

//each log entry: who ran when
struct GanttEntry
{
	char proc_name[16];
	int start;
	int end;
};

struct Process pr_list[MAX_PROC];   //stores all processes
int total_proc = 0;

// \q1 highest priority, q3 lowest
struct Queue q1, q2, q3;

struct GanttEntry timeline[MAX_GANTT];   //timeline
int tl_count = 0;        //logged entries so far


void queue_init(struct Queue* q, int cap)      //initialization
{
	q->front = 0;
	q->back = 0;
	q->count = 0;
	q->cap = cap;
}

int queue_push(struct Queue* q, int idx)    //pointer to the queue we pushing
{
	if (q->count >= q->cap) 
	{
		printf("Queue is full, cannot add more!!\n");
		return 0;
	}
	q->items[q->back] = idx;
	// circular so wrap around when we hit end
	q->back = (q->back + 1) % q->cap;
	q->count++;
	return 1;
}

int queue_pop(struct Queue* q)
{
	if (q->count == 0)
	{
		return -1;
	}
	int val = q->items[q->front];
	q->front = (q->front + 1) % q->cap;
	q->count--;
	return val;
}

int queue_empty(struct Queue* q)
{
	return q->count == 0;
}

//manual implementation of string functions
// cant use stdlib ones
void str_copy(char* dest, const char* src)
{
	int k = 0;
	while (src[k] != '\0')
	{
		dest[k] = src[k];
		k++;
	}
	dest[k] = '\0';  // null terminator at end
}

int str_equal(const char* s1, const char* s2)
{
	int k = 0;
	while (s1[k] && s2[k]) 
	{
		if (s1[k] != s2[k]) return 0;
		k++;
	}
	// both should end at same point
	return s1[k] == s2[k];
}

int read_input(const char* filename)
{
	FILE* fp = fopen(filename, "r");
	if (fp == NULL)
	{
		printf("Couldnot open file: %s\n", filename);
		return 0;

	}

	int line_num = 0;    // which line we reading
	int ok = 1;   //current line data valid or not

	//max 15 characters for pid name
	while (fscanf(fp, "%15s %d %d %d",pr_list[total_proc].pid,&pr_list[total_proc].arrival,
		&pr_list[total_proc].burst_total,
		&pr_list[total_proc].dis_flag) == 4)
	{
		line_num++;

		// basic input validation, skip bad lines
		if (pr_list[total_proc].arrival < 0) 
		{
			printf("Line %d -> arrival time is negative\n", line_num);
			ok = 0;
		}
		if (pr_list[total_proc].burst_total <= 0) 
		{
			printf("Line %d -> burst time must be at least 1\n", line_num);
			ok = 0;
		}
		if (pr_list[total_proc].dis_flag != 0 && pr_list[total_proc].dis_flag != 1) 
		{
			printf("Line %d -> disrupt flag must be 0 or 1\n", line_num);
			ok = 0;
		}
		if (total_proc >= MAX_PROC - 1) 
		{
			printf("Too many processes (limit is %d)\n", MAX_PROC);
			fclose(fp);
			return 0;
		}
		if (!ok)
		{
			fclose(fp);
			return 0;
		}

		// initialize runtime fields
		pr_list[total_proc].remaining = pr_list[total_proc].burst_total;
		pr_list[total_proc].cur_queue = 0;
		pr_list[total_proc].tq_remain = 0;
		pr_list[total_proc].interrupts = 0;
		pr_list[total_proc].finish_time = 0;
		pr_list[total_proc].finished = 0;
		total_proc++;


	}

	fclose(fp);

	if (total_proc == 0)
	{
		printf("No processes found in the file!!\n");
		return 0;
	}

	// warn if two processes share the same name
	// nested loop, not the fastest but works fine for small inputs
	int a, b;
	for (a = 0; a < total_proc; a++)
	{
		for (b = a + 1; b < total_proc; b++)
		{
			if (str_equal(pr_list[a].pid, pr_list[b].pid))
			{
				printf("Duplicate name '%s' at entries %d and %d\n", pr_list[a].pid, a + 1, b + 1);
			}
		}
	}


	return 1;
}


// puts a process into the right queue and sets its quantum
void assign_to_queue(int idx, int lvl)
{
	pr_list[idx].cur_queue = lvl;

	if (lvl == 1) 
	{
		pr_list[idx].tq_remain = Q1_TQ;
		queue_push(&q1, idx);
	}
	else if (lvl == 2) 
	{
		pr_list[idx].tq_remain = Q2_TQ;
		queue_push(&q2, idx);
	}
	else 
	{
		// q3 just runs to completion, set tq high
		pr_list[idx].tq_remain = Q3_TQ;
		queue_push(&q3, idx);

	}
}

void check_arrivals(int t)
{
	int a;
	for (a = 0; a < total_proc; a++)
	{	//arrived, not finished, not in queue -> add to queue1
		if (!pr_list[a].finished && pr_list[a].arrival == t && pr_list[a].cur_queue == 0)
			assign_to_queue(a, 1);
	}
}

void log_gantt(const char* name, int t_start, int t_end)
{
	if (t_start == t_end)
		return;   // zero length, skip

	// if same process continues from last slot just extend it
	if (tl_count > 0&& str_equal(timeline[tl_count - 1].proc_name, name)&& timeline[tl_count - 1].end == t_start)
	{
		timeline[tl_count - 1].end = t_end;
		return;
	}

	if (tl_count >= MAX_GANTT)
	{
		printf("Gantt log is full!!\n");
		return;
	}


	str_copy(timeline[tl_count].proc_name, name);
	timeline[tl_count].start = t_start;
	timeline[tl_count].end = t_end;
	tl_count++;
}

void run_simulation()
{
	queue_init(&q1, MAX_PROC * 100);
	queue_init(&q2, MAX_PROC * 100);
	queue_init(&q3, MAX_PROC * 100);

	int clk = 0;  //simulation time
	int done = 0;

	// upper time bound (safety against infinite loops)
	// add all bursts + arrivals just to get a safe ceiling
	int tlimit = 100;
	int a;
	for (a = 0; a < total_proc; a++)
	{
		tlimit += pr_list[a].burst_total + pr_list[a].arrival;
	}
	check_arrivals(0);

	while (done < total_proc) 
	{

		if (clk > tlimit)
		{
			printf("Simulation ran too long, something is wrong!!\n");
			break;
		}

		// figure out which queue to pick from
		// highest priority first, then fall through
		struct Queue* picked_q = NULL;
		int lvl = 0;
		int tq = 0;

		if (!queue_empty(&q1))
		{ 
			picked_q = &q1; lvl = 1; tq = Q1_TQ; 
		}
		else if (!queue_empty(&q2))
		{
			picked_q = &q2; lvl = 2; tq = Q2_TQ;
		}
		else if(!queue_empty(&q3)) 
		{
			picked_q = &q3; lvl = 3; tq = Q3_TQ; 
		}
		else 
		{
			// CPU idle, just wait for next arrival
			clk++;
			check_arrivals(clk);
			continue;
		}

		int p = queue_pop(picked_q);
		if (p < 0 || p >= total_proc)
		{
			printf("Invalid process index popped!!\n");
			break;

		}

		//determine allowed quantum
		int allowed = pr_list[p].tq_remain;
		if (allowed <= 0) allowed = tq;   // safety fallback

		int t0 = clk, ran, cut;
		ran = cut = 0;

		// run tick by tick
		while (ran < allowed && pr_list[p].remaining > 0) 
		{
			clk++;
			ran++;
			pr_list[p].remaining--;
			pr_list[p].tq_remain--;

			check_arrivals(clk);

			// preemption: higher priority queue just got someone
			// q1 cant be preempted since its already highest
			if (lvl == 2 && !queue_empty(&q1))
			{ 
				cut = 1; break; 
			}
			if (lvl == 3 && (!queue_empty(&q1) || !queue_empty(&q2)))
			{ cut = 1; break; 
			}
		}

		log_gantt(pr_list[p].pid, t0, clk);

		// process finished completely
		if (pr_list[p].remaining == 0) 
		{
			pr_list[p].finished = 1;
			pr_list[p].finish_time = clk;
			done++;
			continue;
		}

		// got cut off by a higher-priority arrival
		if (cut)
		{
			pr_list[p].interrupts++;

			
			if (pr_list[p].dis_flag == 0)
			{
				if (pr_list[p].cur_queue == 1) 
					pr_list[p].tq_remain = Q1_TQ;
				else if (pr_list[p].cur_queue == 2) 
					 pr_list[p].tq_remain = Q2_TQ;
				else                             
					   pr_list[p].tq_remain = Q3_TQ;
			}

			// every 3rd interruption -> promote to higher queue
			if (pr_list[p].interrupts % 3 == 0) 
			{
				int go_up = pr_list[p].cur_queue - 1;
				if (go_up < 1) go_up = 1;    // already at top, stay there
				pr_list[p].cur_queue = 0;    // reset so assign_to_queue works
				assign_to_queue(p, go_up);
			}
			else 
			{
				// go back to end of same queue
				queue_push(picked_q, p);
			}
			continue;


		}

		// quantum expired normally -> move to lower queue
		if (ran >= tq || pr_list[p].tq_remain <= 0)
		{
			int go_down = pr_list[p].cur_queue + 1;
			if (go_down > 3) go_down = 3;    // already at bottom
			pr_list[p].cur_queue = 0;
			assign_to_queue(p, go_down);
		}
		else
		{
			
			queue_push(picked_q, p);
		}
	}
}

void print_gantt()
{
	printf("\n========== Gantt Chart ==========\n");

	if (tl_count == 0)
	{
		printf("  (nothing to show)\n");
		return;
	}


	int a;
	for (a = 0; a < tl_count; a++)
	{
		printf("  %3d  %-10s  %3d\n", timeline[a].start, timeline[a].proc_name, timeline[a].end);
	}
}

void print_results()
{
	int sum_tat = 0;
	int sum_wt = 0;

	printf("\n========== Process Results ==========\n");
	printf("%-10s  %4s  %4s  %4s  %5s  %5s\n", "Process", "AT", "BT", "CT", "TAT", "WT");

	int a;
	for (a = 0; a < total_proc; a++) 
	{


		if (!pr_list[a].finished)
		{
			printf("%-10s  (not finished - check scheduler)\n", pr_list[a].pid);
			continue;
		}

		int tat = pr_list[a].finish_time - pr_list[a].arrival;
		int wt = tat - pr_list[a].burst_total;

		// shouldnt go negative but just in case
		if (wt < 0) 
		{
			printf("Negative waiting time for %s\n", pr_list[a].pid);
			wt = 0;
		}

		sum_tat += tat;
		sum_wt += wt;

		printf("%-10s  %4d  %4d  %4d  %5d  %5d\n",
			pr_list[a].pid,
			pr_list[a].arrival,
			pr_list[a].burst_total,
			pr_list[a].finish_time,
			tat, wt);
	}

	printf("Average TAT = %.2f\n", (float)sum_tat / total_proc);
	printf("Average WT  = %.2f\n", (float)sum_wt / total_proc);
}

int main()
{
	printf("=== MLFQ Scheduler (OS Assignment) ===\n\n");

	if (!read_input("processes.txt"))
	{
		printf("Exiting due to input error!!\n");
		return 1;

	}

	printf("Processes loaded: %d\n", total_proc);

	run_simulation();
	print_gantt();
	print_results();

	return 0;
}

