#include <cerrno>
#include <cctype>
#include <csignal>
#include <ctime>
#include <iostream>
#include <string>
#include <semaphore.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <ctime>
#include <random>

struct entry {
    char name[11]; // required maximum length of 10 characters + null terminator
    double price;
};

struct header {
    int in;
    int out;
};

const char *shm_name = "/pc_shm";

void print_timestamp()
{
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);

    tm t;
    localtime_r(&ts.tv_sec, &t);

    char buffer[100];
    strftime(buffer, sizeof(buffer), "%m/%d/%Y %H:%M:%S", &t);

    long milliseconds = ts.tv_nsec / 1000000;
    fprintf(stderr, "%s.%03ld ", buffer, milliseconds);
}

volatile sig_atomic_t stop_flag = 0;
void handle_sigint(int) 
{
    stop_flag = 1;
}

int main(int argc , char *argv[]) 
{
    if(argc != 6)
    {
        fprintf(stderr, " usage : %s <commudity> <mean> <stddev> <sleep time> <n>\n", argv[0]);
        return 1;
    }

    const char *commudity = argv[1];
    double mean = strtod(argv[2], NULL);
    double stddev = strtod(argv[3], NULL);
    long sleep_ms = strtol(argv[4], NULL, 10);
    long n = strtol(argv[5], NULL, 10);

    if (n <= 0) {
        fprintf(stderr,"INVALID size\n");
        return 1;
    }

    if (strlen(commudity) > 10) {
        fprintf(stderr,"INVALID commudity name\n");
        return 1;
    }

    size_t shm_size = sizeof(header) + n * sizeof(entry);
    int shm_fd = shm_open(shm_name, O_RDWR | O_CREAT , 0666);

    if(shm_fd == -1) {
        perror("shm_open");
        return 1;
    }

    if(ftruncate(shm_fd, shm_size) == -1) {
        perror("ftruncate");
        close(shm_fd);
        return 1;
    }

    void *shm_ptr = mmap(0, shm_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);

    if(shm_ptr == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        return 1;
    }

    close(shm_fd);

    header *hdr = (header *)shm_ptr;
    entry *entries = (entry *)((char *)shm_ptr + sizeof(header));

    // printf("commudity: %s\n", commudity);
    // printf("Shared memory created with name: %s\n", shm_name);
    // printf("mappped %zu bytes of shared memory\n", shm_size);


    const char *mutex_name = "/pc_mutex";
    const char *empty_name = "/pc_empty";
    const char *full_name = "/pc_full";

    sem_t *mutex = sem_open(mutex_name, O_CREAT, 0666, 1);
    sem_t *empty = sem_open(empty_name, O_CREAT, 0666, n);
    sem_t *full = sem_open(full_name, O_CREAT, 0666, 0);

    if(mutex == SEM_FAILED || empty == SEM_FAILED || full == SEM_FAILED) {
        perror("sem_open");
        munmap(shm_ptr, shm_size);
        return 1;
    }

    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<double> dist(mean, stddev); 

    struct sigaction sa;
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    while (!stop_flag) 
    {
        double price = dist(gen);

        print_timestamp();//1
        fprintf(stderr, "%s: generating a new value %.2f\n",commudity, price);

        if(sem_wait(empty) == -1)  break;

        print_timestamp();//2
        fprintf(stderr, "%s: trying to get mutex on shared buffer\n",commudity);

        if(sem_wait(mutex) == -1) 
        {
            sem_post(empty); 
            break;
        }

        print_timestamp();//3
        fprintf(stderr, "%s: placing %.2f on shared buffer\n",commudity, price);

        strcpy(entries[hdr->in].name, commudity);
        entries[hdr->in].price = price;
        hdr->in = (hdr->in + 1) % n;  

        // printf("Producer: %s %.2f\n", commudity, price);
        // fflush(stdout);

        sem_post(mutex); 
        sem_post(full); 

        print_timestamp();//2
        fprintf(stderr, "%s: sleeping for %ld ms\n",commudity, sleep_ms);
        
        usleep(sleep_ms * 1000);

    }
    sem_close(mutex);
    sem_close(empty);
    sem_close(full);
    munmap(shm_ptr, shm_size);
    return 0;
}