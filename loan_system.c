/*
 * Loan Management System - small bank / society
 * Terminal based, plain C, data saved in binary files.
 *
 * Compile: gcc loan_system.c -o loan_system -lm
 * Run    : ./loan_system
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MEMBER_FILE "members.dat"
#define LOAN_FILE   "loans.dat"

typedef struct {
    int  id;
    char name[50];
    char phone[15];
    int  active;            /* 1 = active member */
} Member;

typedef struct {
    int    loan_id;
    int    member_id;
    double principal;
    double rate;            /* annual interest rate in % */
    int    months;
    double emi;             /* monthly installment */
    double total_payable;   /* emi * months */
    double paid;            /* amount repaid so far */
    int    closed;          /* 1 = fully repaid */
} Loan;

/* ---------- helpers ---------- */

void clear_input(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

int read_int(const char *prompt) {
    int v;
    printf("%s", prompt);
    while (scanf("%d", &v) != 1) {
        clear_input();
        printf("Invalid input. %s", prompt);
    }
    clear_input();
    return v;
}

double read_double(const char *prompt) {
    double v;
    printf("%s", prompt);
    while (scanf("%lf", &v) != 1) {
        clear_input();
        printf("Invalid input. %s", prompt);
    }
    clear_input();
    return v;
}

void read_string(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    if (fgets(buf, size, stdin)) {
        buf[strcspn(buf, "\n")] = '\0';
    }
}

int next_id(const char *file, size_t rec_size) {
    FILE *fp = fopen(file, "rb");
    if (!fp) return 1;
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp) / (long)rec_size;
    fclose(fp);
    return (int)n + 1;
}

/* EMI = P * r * (1+r)^n / ((1+r)^n - 1), r = monthly rate */
double calc_emi(double p, double annual_rate, int months) {
    double r = annual_rate / 12.0 / 100.0;
    if (r == 0) return p / months;
    double f = pow(1 + r, months);
    return p * r * f / (f - 1);
}

/* ---------- members ---------- */

int find_member(int id, Member *out) {
    FILE *fp = fopen(MEMBER_FILE, "rb");
    Member m;
    if (!fp) return 0;
    while (fread(&m, sizeof(Member), 1, fp) == 1) {
        if (m.id == id && m.active) {
            if (out) *out = m;
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    return 0;
}

void add_member(void) {
    Member m;
    m.id = next_id(MEMBER_FILE, sizeof(Member));
    read_string("Name  : ", m.name, sizeof(m.name));
    read_string("Phone : ", m.phone, sizeof(m.phone));
    m.active = 1;

    FILE *fp = fopen(MEMBER_FILE, "ab");
    if (!fp) { printf("Cannot open file!\n"); return; }
    fwrite(&m, sizeof(Member), 1, fp);
    fclose(fp);
    printf("Member added. Member ID = %d\n", m.id);
}

void list_members(void) {
    FILE *fp = fopen(MEMBER_FILE, "rb");
    Member m;
    if (!fp) { printf("No members yet.\n"); return; }
    printf("\n%-5s %-25s %-15s\n", "ID", "Name", "Phone");
    printf("---------------------------------------------\n");
    while (fread(&m, sizeof(Member), 1, fp) == 1)
        if (m.active)
            printf("%-5d %-25s %-15s\n", m.id, m.name, m.phone);
    fclose(fp);
}

/* ---------- loans ---------- */

void issue_loan(void) {
    Loan l;
    Member m;
    int mid = read_int("Member ID: ");
    if (!find_member(mid, &m)) { printf("Member not found.\n"); return; }

    l.loan_id   = next_id(LOAN_FILE, sizeof(Loan));
    l.member_id = mid;
    l.principal = read_double("Loan amount        : ");
    l.rate      = read_double("Annual interest (%): ");
    l.months    = read_int   ("Duration (months)  : ");

    if (l.principal <= 0 || l.months <= 0 || l.rate < 0) {
        printf("Invalid loan details.\n");
        return;
    }

    l.emi           = calc_emi(l.principal, l.rate, l.months);
    l.total_payable = l.emi * l.months;
    l.paid          = 0;
    l.closed        = 0;

    FILE *fp = fopen(LOAN_FILE, "ab");
    if (!fp) { printf("Cannot open file!\n"); return; }
    fwrite(&l, sizeof(Loan), 1, fp);
    fclose(fp);

    printf("\nLoan sanctioned to %s\n", m.name);
    printf("Loan ID       : %d\n", l.loan_id);
    printf("Monthly EMI   : %.2f\n", l.emi);
    printf("Total payable : %.2f\n", l.total_payable);
}

void print_loan_row(const Loan *l) {
    printf("%-6d %-7d %-11.2f %-6.2f %-7d %-10.2f %-11.2f %-8s\n",
           l->loan_id, l->member_id, l->principal, l->rate, l->months,
           l->emi, l->total_payable - l->paid,
           l->closed ? "Closed" : "Active");
}

void print_loan_header(void) {
    printf("\n%-6s %-7s %-11s %-6s %-7s %-10s %-11s %-8s\n",
           "LoanID", "Member", "Principal", "Rate%", "Months",
           "EMI", "Balance", "Status");
    printf("-----------------------------------------------------------------------------\n");
}

void list_loans(int only_member) {   /* only_member = 0 -> all loans */
    FILE *fp = fopen(LOAN_FILE, "rb");
    Loan l;
    int found = 0;
    if (!fp) { printf("No loans yet.\n"); return; }
    print_loan_header();
    while (fread(&l, sizeof(Loan), 1, fp) == 1) {
        if (only_member == 0 || l.member_id == only_member) {
            print_loan_row(&l);
            found = 1;
        }
    }
    fclose(fp);
    if (!found) printf("(no records)\n");
}

void repay_loan(void) {
    int id = read_int("Loan ID: ");
    FILE *fp = fopen(LOAN_FILE, "rb+");
    Loan l;
    if (!fp) { printf("No loans yet.\n"); return; }

    while (fread(&l, sizeof(Loan), 1, fp) == 1) {
        if (l.loan_id == id) {
            if (l.closed) { printf("Loan already closed.\n"); fclose(fp); return; }

            double balance = l.total_payable - l.paid;
            printf("Balance due: %.2f  (EMI %.2f)\n", balance, l.emi);
            double amt = read_double("Payment amount: ");

            if (amt <= 0)       { printf("Invalid amount.\n"); fclose(fp); return; }
            if (amt > balance)  { printf("Amount exceeds balance. Max %.2f\n", balance); fclose(fp); return; }

            l.paid += amt;
            if (l.total_payable - l.paid < 0.01) l.closed = 1;

            fseek(fp, -(long)sizeof(Loan), SEEK_CUR);
            fwrite(&l, sizeof(Loan), 1, fp);
            printf("Payment received. Remaining: %.2f%s\n",
                   l.total_payable - l.paid, l.closed ? "  -> LOAN CLOSED" : "");
            fclose(fp);
            return;
        }
    }
    fclose(fp);
    printf("Loan not found.\n");
}

void member_statement(void) {
    Member m;
    int mid = read_int("Member ID: ");
    if (!find_member(mid, &m)) { printf("Member not found.\n"); return; }
    printf("\nStatement for %s (ID %d, %s)\n", m.name, m.id, m.phone);
    list_loans(mid);
}

void summary(void) {
    FILE *fp = fopen(LOAN_FILE, "rb");
    Loan l;
    int total = 0, active = 0;
    double lent = 0, outstanding = 0, collected = 0;
    if (!fp) { printf("No loans yet.\n"); return; }
    while (fread(&l, sizeof(Loan), 1, fp) == 1) {
        total++;
        if (!l.closed) active++;
        lent        += l.principal;
        collected   += l.paid;
        outstanding += l.total_payable - l.paid;
    }
    fclose(fp);
    printf("\n--- Bank Summary ---\n");
    printf("Total loans issued : %d (active: %d)\n", total, active);
    printf("Total principal    : %.2f\n", lent);
    printf("Total collected    : %.2f\n", collected);
    printf("Total outstanding  : %.2f\n", outstanding);
}

/* ---------- main ---------- */

int main(void) {
    int choice;
    do {
        printf("\n===== LOAN MANAGEMENT SYSTEM =====\n");
        printf("1. Add member\n");
        printf("2. List members\n");
        printf("3. Issue loan\n");
        printf("4. List all loans\n");
        printf("5. Repay loan\n");
        printf("6. Member loan statement\n");
        printf("7. Bank summary\n");
        printf("0. Exit\n");
        choice = read_int("Choice: ");

        switch (choice) {
            case 1: add_member();       break;
            case 2: list_members();     break;
            case 3: issue_loan();       break;
            case 4: list_loans(0);      break;
            case 5: repay_loan();       break;
            case 6: member_statement(); break;
            case 7: summary();          break;
            case 0: printf("Goodbye!\n"); break;
            default: printf("Invalid choice.\n");
        }
    } while (choice != 0);
    return 0;
}
