#ifndef LOG_SISTEM_H
#define LOG_SISTEM_H

#include <pthread.h>
#include <time.h>

#define BROJ_WORKERA 6
#define KAPACITET_OBRADE 128
#define MAX_LINIJA 8192

typedef struct{
    char putanja[1024];
    time_t vremeModifikacije;
    long poslednjiRedniBroj;
} SkeniraniFajl;

typedef struct{
    SkeniraniFajl *fajlovi;
    int broj;
    int kapacitet;
    pthread_mutex_t mutex;
} NizSkeniranih;

typedef struct{
    char putanje[KAPACITET_OBRADE][1024];
    int prvi;
    int poslednji;
    int broj;
    pthread_mutex_t mutex;
    pthread_cond_t imaMesta;
    pthread_cond_t imaFajlova;
} NizZaObradu;

typedef struct{
    long ukupnoFajlova;
    long ukupnoLinija;
    long brojError;
    long brojWarning;
    long brojInfo;
    pthread_mutex_t mutex;
} Statistika;

typedef struct{
    char poruka[1024];
    long broj;
} LogPoruka;

typedef struct{
    LogPoruka *poruke;
    int broj;
    int kapacitet;
    pthread_mutex_t mutex;
} ListaPoruka;

extern NizSkeniranih nizSkeniranih;
extern NizZaObradu nizZaObradu;
extern Statistika statistika;
extern ListaPoruka listaPoruka;

extern volatile int radi;
extern volatile int watchAktivan;

void inicijalizujStrukture(void);

void obradu_dodaj(const char *putanja);
int obradu_uzmi(char *putanja);

void poruka_dodaj(const char *poruka);

int parsirajLog(const char *linija, long *redniBroj, char *nivo, char *poruka);

void obradiFajl(const char *putanja);
void *workerFunkcija(void *arg);

int proveriFajl(const char *putanja, time_t vreme);
void *scannerFunkcija(void *arg);

void ispisiStatistiku(void);
void ispisiTop(int n);
void *watchFunkcija(void *arg);

#endif
