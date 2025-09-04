// list_mutex.c
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef NULL
#define NULL ((void *)0)
#endif

#define MAX_KEY 65536

typedef struct Node
{
    int data;
    struct Node *next;
} Node;

// shared state
static Node *head_p = NULL;
static pthread_mutex_t list_mutex; // protects entire list
static pthread_mutex_t idx_mutex;  // protects global index during work distribution

// workload
typedef enum
{
    OP_MEMBER = 0,
    OP_INSERT = 1,
    OP_DELETE = 2
} Op;
static Op *ops = NULL;
static int *vals = NULL;
static int m = 0;
static int next_idx = 0;

// prototypes
static int Member_nolock(int value);
static int Insert_nolock(int value);
static int Delete_nolock(int value);
static void free_list(void);
static int insert_unique_seed(int value); // used during initial population without races
static void shuffle_ops(Op *a, int n, unsigned int *rng);

static inline uint64_t nsec_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void *worker(void *arg)
{
    (void)arg;
    while (1)
    {
        int i;
        pthread_mutex_lock(&idx_mutex);
        i = next_idx++;
        pthread_mutex_unlock(&idx_mutex);
        if (i >= m)
            break;

        int v = vals[i];
        switch (ops[i])
        {
        case OP_MEMBER:
            pthread_mutex_lock(&list_mutex);
            (void)Member_nolock(v);
            pthread_mutex_unlock(&list_mutex);
            break;
        case OP_INSERT:
            pthread_mutex_lock(&list_mutex);
            (void)Insert_nolock(v);
            pthread_mutex_unlock(&list_mutex);
            break;
        case OP_DELETE:
            pthread_mutex_lock(&list_mutex);
            (void)Delete_nolock(v);
            pthread_mutex_unlock(&list_mutex);
            break;
        }
    }
    return NULL;
}

// Sorted-list operations (no internal locking; caller holds list_mutex)
static int Member_nolock(int value)
{
    Node *curr = head_p;
    while (curr != NULL && curr->data < value)
        curr = curr->next;
    return (curr != NULL && curr->data == value);
}
static int Insert_nolock(int value)
{
    Node *curr = head_p, *pred = NULL;
    while (curr != NULL && curr->data < value)
    {
        pred = curr;
        curr = curr->next;
    }
    if (curr != NULL && curr->data == value)
        return 0; // no duplicates
    Node *n = (Node *)malloc(sizeof *n);
    if (!n)
        return 0;
    n->data = value;
    n->next = curr;
    if (!pred)
        head_p = n;
    else
        pred->next = n;
    return 1;
}
static int Delete_nolock(int value)
{
    Node *curr = head_p, *pred = NULL;
    while (curr != NULL && curr->data < value)
    {
        pred = curr;
        curr = curr->next;
    }
    if (curr == NULL || curr->data != value)
        return 0;
    if (!pred)
        head_p = curr->next;
    else
        pred->next = curr->next;
    free(curr);
    return 1;
}

static int insert_unique_seed(int value)
{
    // used before threads start; no locking needed yet
    return Insert_nolock(value);
}

static void free_list(void)
{
    Node *c = head_p;
    while (c)
    {
        Node *n = c->next;
        free(c);
        c = n;
    }
    head_p = NULL;
}

static void shuffle_ops(Op *a, int n, unsigned int *rng)
{
    for (int i = n - 1; i > 0; --i)
    {
        int j = rand_r(rng) % (i + 1);
        Op t = a[i];
        a[i] = a[j];
        a[j] = t;
        int tv = vals[i];
        vals[i] = vals[j];
        vals[j] = tv;
    }
}

int main(int argc, char **argv)
{
    if (argc != 7)
    {
        fprintf(stderr, "usage: %s <threads> <n> <m> <mMember> <mInsert> <mDelete>\n", argv[0]);
        return 1;
    }
    int threads = (int)strtol(argv[1], NULL, 10);
    int n = (int)strtol(argv[2], NULL, 10);
    m = (int)strtol(argv[3], NULL, 10);
    double fMem = atof(argv[4]);
    double fIns = atof(argv[5]);
    double fDel = atof(argv[6]);

    if (threads <= 0 || n < 0 || m <= 0 || fMem < 0 || fIns < 0 || fDel < 0)
    {
        fprintf(stderr, "invalid arguments\n");
        return 1;
    }
    double sum = fMem + fIns + fDel;
    if (fabs(sum - 1.0) > 1e-9)
    {
        fprintf(stderr, "fractions must sum to 1.0\n");
        return 1;
    }

    // Seed RNG with high-entropy seed
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    unsigned int rng = (unsigned int)(ts.tv_nsec ^ ts.tv_sec);

    // Initial unique population
    for (int i = 0; i < n;)
    {
        int v = (int)(rand_r(&rng) % MAX_KEY);
        if (insert_unique_seed(v))
            ++i;
    }

    // Prepare exact workload with required mix
    int mMember = (int)(m * fMem + 0.5);
    int mInsert = (int)(m * fIns + 0.5);
    int mDelete = m - (mMember + mInsert);

    ops = (Op *)malloc(sizeof(Op) * m);
    vals = (int *)malloc(sizeof(int) * m);
    if (!ops || !vals)
    {
        fprintf(stderr, "oom\n");
        return 1;
    }

    int k = 0;
    for (int i = 0; i < mMember; i++)
        ops[k++] = OP_MEMBER;
    for (int i = 0; i < mInsert; i++)
        ops[k++] = OP_INSERT;
    for (int i = 0; i < mDelete; i++)
        ops[k++] = OP_DELETE;
    for (int i = 0; i < m; i++)
        vals[i] = (int)(rand_r(&rng) % MAX_KEY);
    shuffle_ops(ops, m, &rng);

    pthread_mutex_init(&list_mutex, NULL);
    pthread_mutex_init(&idx_mutex, NULL);

    pthread_t *th = (pthread_t *)malloc(sizeof(pthread_t) * threads);
    if (!th)
    {
        fprintf(stderr, "oom\n");
        return 1;
    }

    uint64_t t0 = nsec_now();
    for (int t = 0; t < threads; ++t)
        pthread_create(&th[t], NULL, worker, NULL);
    for (int t = 0; t < threads; ++t)
        pthread_join(th[t], NULL);
    uint64_t t1 = nsec_now();

    double seconds = (t1 - t0) / 1e9;
    printf("%.9f\n", seconds);

    pthread_mutex_destroy(&list_mutex);
    pthread_mutex_destroy(&idx_mutex);
    free(th);
    free(ops);
    free(vals);
    free_list();
    return 0;
}
