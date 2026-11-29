#include <iostream>
#include <string>
#include <semaphore.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <csignal>
#include <cerrno>

// same struct definitions as in producer file
struct entry {
    char name[11]; // required maximum length of 10 characters + null terminator
    double price;
};

struct header {
    int in;
    int out;
};

const char *shm_name = "/pc_shm";

const char *commodity_names[] = {"ALUMINIUM", "COPPER", "COTTON", "CRUDEOIL", "GOLD", "LEAD","MENTHAOIL", "NATURALGAS", "NICKEL", "SILVER", "ZINC"};
const int num_commodities = 11;
const int window_size = 5; 

struct commodity_data 
{
    double history[window_size];
    int count;
    int next_index;
    double price;
    double mean;

    int price_direction; 
    int mean_direction;
};

const char *reset = "\033[0m";
const char *red = "\033[31m";
const char *green = "\033[32m";
const char *cyan = "\033[36m";

const char *color_for_direction(int direction) 
{
    if (direction > 0) 
    {
        return green;
    } 
    else if (direction < 0) 
    {
        return red;
    } 
    else 
    {
        return cyan;
    }
}

const char *arrow_for_direction(int direction) 
{
    if (direction > 0) 
    {
        return "↑";
    } 
    else if (direction < 0) 
    {
        return "↓";
    } 
    else 
    {
        return " ";
    }
}

void render(const commodity_data *data)
{
    // std::string out = "\033[1;1H\033[2J";
    std::string out = "\033[H\033[J";
    char line[256];

    const char *border = "+------------+----------+----------+\n";
    out += border;

    snprintf(line, sizeof(line),"| %-10s | %-9s | %-9s |\n","Commodity", "Price","AvgPrice");
    out += line;

    out += border;

    for (int i = 0; i < num_commodities; ++i)
    {
        snprintf(line, sizeof(line),
                 "| %-10s | %s%7.2f%s%s | %s%7.2f%s%s |\n",
                 commodity_names[i],
                 color_for_direction(data[i].price_direction),
                 data[i].price,
                 arrow_for_direction(data[i].price_direction),
                 reset,
                 color_for_direction(data[i].mean_direction),
                 data[i].mean,
                 arrow_for_direction(data[i].mean_direction),
                 reset);

        out += line;
    }

    out += border;

    fwrite(out.data(), 1, out.size(), stdout);
    fflush(stdout);
}

int find_commodity_index(const char *name) 
{
    for (int i = 0; i < num_commodities; ++i) 
    {
        if (strcasecmp(name, commodity_names[i]) == 0) 
        {
            return i;
        }
    }
    return -1; 
}

void update_commodity_data(commodity_data &data, double new_price) 
{
    double old_price = data.price;
    double old_mean = data.mean;

    data.price = new_price;
    data.history[data.next_index] = new_price;
    data.next_index = (data.next_index + 1) % window_size;
    if (data.count < window_size) 
    {
        data.count++;
    }
    double sum = 0.0;
    for (int i = 0; i < data.count; ++i) 
    {
        sum += data.history[i];
    }
    data.mean = sum / data.count;
    if(new_price > old_price) 
    {
        data.price_direction = 1; 
    } 
    else if(new_price < old_price) 
    {
        data.price_direction = -1; 
    } 
    else 
    {
        data.price_direction = 0; 
    }
    if(data.mean > old_mean) 
    {
        data.mean_direction = 1; 
    } 
    else if(data.mean < old_mean) 
    {
        data.mean_direction = -1; 
    } 
    else 
    {
        data.mean_direction = 0; 
    }
}

int main(int argc , char *argv[]) 
{
    if(argc != 2)
    {
        fprintf(stderr, " usage : %s <N>\n", argv[0]);
        return 1;
    }

    long n = strtol(argv[1], NULL, 10);

    if (n <= 0) {
        fprintf(stderr,"INVALID size\n");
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
    
    commodity_data commodities[num_commodities] = {};
    render(commodities); 

    while (true) 
    {
    sem_wait(full);          
    sem_wait(mutex);          

    entry e = entries[hdr->out];
    hdr->out = (hdr->out + 1) % n; 

    sem_post(mutex);    
    sem_post(empty);      

    int index = find_commodity_index(e.name);
    if (index == -1)
    {
        // fprintf(stderr, "Unknown commodity: %s\n", e.name);
        continue;
    }

    update_commodity_data(commodities[index], e.price);
    render(commodities);

    // printf("Received: %s %.2f | Current: %.2f | Mean: %.2f\n",e.name,e.price,commodities[index].price,commodities[index].mean);

    // printf("got %s %.2f\n", e.name, e.price);   
    }
}