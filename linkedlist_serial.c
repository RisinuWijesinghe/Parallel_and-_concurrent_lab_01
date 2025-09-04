#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <stdint.h>

#define MAX_KEY 65536

#ifndef NULL
#define NULL ((void *)0)
#endif

typedef struct Node
{
    int data;
    struct Node *next;
} Node;

typedef enum
{
    OP_MEMBER = 0,
    OP_INSERT = 1,
    OP_DELETE = 2
} Op;

static inline uint64_t nsec_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/* Sorted-list operations */
static int Member(int value, Node *head_p)
{
    Node *curr = head_p;
    while (curr != NULL && curr->data < value)
        curr = curr->next;
    return (curr != NULL && curr->data == value);
}

static Node *Insert(int value, Node *head_p)
{
    Node *curr = head_p, *pred = NULL;
    while (curr != NULL && curr->data < value)
    {
        pred = curr;
        curr = curr->next;
    }
    if (curr != NULL && curr->data == value)
        return head_p; // forbid duplicates
    Node *n = (Node *)malloc(sizeof *n);
    if (!n)
        return head_p; // allocation failed, keep list unchanged
    n->data = value;
    n->next = curr;
    if (!pred)
        return n; // new head
    pred->next = n;
    return head_p;
}

static Node *Delete(int value, Node *head_p)
{
    if (head_p == NULL)
        return NULL;
    if (head_p->data == value)
    {
        Node *new_head = head_p->next;
        free(head_p);
        return new_head;
    }
    Node *curr = head_p;
    while (curr->next != NULL && curr->next->data != value)
        curr = curr->next;
    if (curr->next != NULL)
    {
        Node *del = curr->next;
        curr->next = del->next;
        free(del);
    }
    return head_p;
}

/* Shuffle ops and values together (Fisher–Yates) */
static void shuffle_ops(Op *ops, int *vals, int n, unsigned int *rng)
{
    for (int i = n - 1; i > 0; --i)
    {
        int j = rand_r(rng) % (i + 1);
        Op to = ops[i];
        ops[i] = ops[j];
        ops[j] = to;
        int tv = vals[i];
        vals[i] = vals[j];
        vals[j] = tv;
    }
}

int main(int argc, char **argv)
{
    if (argc != 6)
    {
        fprintf(stderr, "usage: %s <n> <m> <mMember> <mInsert> <mDelete>\n", argv[0]);
        return 1;
    }
    int n = atoi(argv[1]);
    int m = atoi(argv[2]);
    double fMem = atof(argv[3]);
    double fIns = atof(argv[4]);
    double fDel = atof(argv[5]);

    if (n < 0 || m <= 0 || fMem < 0 || fIns < 0 || fDel < 0)
    {
        fprintf(stderr, "invalid args\n");
        return 1;
    }
    double sum = fMem + fIns + fDel;
    if (fabs(sum - 1.0) > 1e-9)
    {
        fprintf(stderr, "fractions must sum to 1.0\n");
        return 1;
    }

    // RNG
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    unsigned int rng = (unsigned int)(ts.tv_nsec ^ ts.tv_sec);

    // Build initial list with n unique values in [0, MAX_KEY)
    Node *head = NULL;
    for (int i = 0; i < n;)
    {
        int v = (int)(rand_r(&rng) % MAX_KEY);
        if (!Member(v, head))
        {
            head = Insert(v, head);
            ++i;
        }
    }

    // Build exact workload arrays so comparisons are fair
    int mMember = (int)(m * fMem + 0.5);
    int mInsert = (int)(m * fIns + 0.5);
    int mDelete = m - (mMember + mInsert);

    Op *ops = (Op *)malloc(sizeof(Op) * m);
    int *vals = (int *)malloc(sizeof(int) * m);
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
    shuffle_ops(ops, vals, m, &rng);

    // Time only the m operations
    uint64_t t0 = nsec_now();
    for (int i = 0; i < m; i++)
    {
        int v = vals[i];
        switch (ops[i])
        {
        case OP_MEMBER:
            (void)Member(v, head);
            break;
        case OP_INSERT:
            if (!Member(v, head))
                head = Insert(v, head);
            break;
        case OP_DELETE:
            head = Delete(v, head);
            break;
        }
    }
    uint64_t t1 = nsec_now();
    double seconds = (t1 - t0) / 1e9;
    printf("%.9f\n", seconds);

    // cleanup
    free(ops);
    free(vals);
    Node *c = head;
    while (c)
    {
        Node *nx = c->next;
        free(c);
        c = nx;
    }
    return 0;
}
