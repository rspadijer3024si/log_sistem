#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#include "log_sistem.h"

NizSkeniranih nizSkeniranih;
NizZaObradu nizZaObradu;
Statistika statistika;
ListaPoruka listaPoruka;

volatile int radi = 1;
volatile int watchAktivan = 0;

void inicijalizujStrukture(void){
    nizSkeniranih.kapacitet = 64;
    nizSkeniranih.broj = 0;
    nizSkeniranih.fajlovi = malloc(nizSkeniranih.kapacitet * sizeof(SkeniraniFajl));
    pthread_mutex_init(&nizSkeniranih.mutex, NULL);

    nizZaObradu.prvi = 0;
    nizZaObradu.poslednji = 0;
    nizZaObradu.broj = 0;
    pthread_mutex_init(&nizZaObradu.mutex, NULL);
    pthread_cond_init(&nizZaObradu.imaMesta, NULL);
    pthread_cond_init(&nizZaObradu.imaFajlova, NULL);

    statistika.ukupnoFajlova = 0;
    statistika.ukupnoLinija = 0;
    statistika.brojError = 0;
    statistika.brojWarning = 0;
    statistika.brojInfo = 0;
    pthread_mutex_init(&statistika.mutex, NULL);

    listaPoruka.kapacitet = 256;
    listaPoruka.broj = 0;
    listaPoruka.poruke = malloc(listaPoruka.kapacitet * sizeof(LogPoruka));
    pthread_mutex_init(&listaPoruka.mutex, NULL);
}

void obradu_dodaj(const char *putanja){
    pthread_mutex_lock(&nizZaObradu.mutex);
    while(nizZaObradu.broj == KAPACITET_OBRADE && radi){
        pthread_cond_wait(&nizZaObradu.imaMesta, &nizZaObradu.mutex);
    }
    if(!radi){
        pthread_mutex_unlock(&nizZaObradu.mutex);
        return;
    }
    strcpy(nizZaObradu.putanje[nizZaObradu.poslednji], putanja);
    nizZaObradu.poslednji = (nizZaObradu.poslednji + 1) % KAPACITET_OBRADE;
    nizZaObradu.broj++;
    pthread_cond_signal(&nizZaObradu.imaFajlova);
    pthread_mutex_unlock(&nizZaObradu.mutex);
}

int obradu_uzmi(char *putanja){
    pthread_mutex_lock(&nizZaObradu.mutex);
    while(nizZaObradu.broj == 0 && radi){
        pthread_cond_wait(&nizZaObradu.imaFajlova, &nizZaObradu.mutex);
    }
    if(nizZaObradu.broj == 0 && !radi){
        pthread_mutex_unlock(&nizZaObradu.mutex);
        return 0;
    }
    strcpy(putanja, nizZaObradu.putanje[nizZaObradu.prvi]);
    nizZaObradu.prvi = (nizZaObradu.prvi + 1) % KAPACITET_OBRADE;
    nizZaObradu.broj--;
    pthread_cond_signal(&nizZaObradu.imaMesta);
    pthread_mutex_unlock(&nizZaObradu.mutex);
    return 1;
}

void poruka_dodaj(const char *poruka){
    pthread_mutex_lock(&listaPoruka.mutex);
    for(int i = 0; i < listaPoruka.broj; i++){
        if(strcmp(listaPoruka.poruke[i].poruka, poruka) == 0){
            listaPoruka.poruke[i].broj++;
            pthread_mutex_unlock(&listaPoruka.mutex);
            return;
        }
    }
    if(listaPoruka.broj == listaPoruka.kapacitet){
        listaPoruka.kapacitet *= 2;
        listaPoruka.poruke = realloc(listaPoruka.poruke,
                                     listaPoruka.kapacitet * sizeof(LogPoruka));
    }
    strcpy(listaPoruka.poruke[listaPoruka.broj].poruka, poruka);
    listaPoruka.poruke[listaPoruka.broj].broj = 1;
    listaPoruka.broj++;
    pthread_mutex_unlock(&listaPoruka.mutex);
}

int parsirajLog(const char *linija, long *redniBroj, char *nivo, char *poruka){
    const char *p = linija;
    char *kraj;

    long broj = strtol(p, &kraj, 10);
    if(kraj == p){
        return 0;
    }
    if(*kraj != '.'){
        return 0;
    }
    *redniBroj = broj;
    p = kraj + 1;

    const char *kljuc = strstr(p, "severity=\"");
    if(kljuc == NULL){
        return 0;
    }
    kljuc += strlen("severity=\"");

    int i = 0;
    while(kljuc[i] != '\"' && kljuc[i] != '\0'){
        nivo[i] = kljuc[i];
        i++;
    }
    if(kljuc[i] != '\"'){
        return 0;
    }
    nivo[i] = '\0';

    const char *posleNivoa = kljuc + i + 1;
    while(*posleNivoa == ' '){
        posleNivoa++;
    }
    strcpy(poruka, posleNivoa);

    int duzina = strlen(poruka);
    while(duzina > 0 && (poruka[duzina - 1] == '\n' ||
        poruka[duzina - 1] == '\r' ||
        poruka[duzina - 1] == ' ')){
        poruka[duzina - 1] = '\0';
    duzina--;
        }
        return 1;
}

void obradiFajl(const char *putanja){
    long poslednjiObradjeni = -1;
    int indeks = -1;
    int prviPut = 0;

    pthread_mutex_lock(&nizSkeniranih.mutex);
    for(int i = 0; i < nizSkeniranih.broj; i++){
        if(strcmp(nizSkeniranih.fajlovi[i].putanja, putanja) == 0){
            poslednjiObradjeni = nizSkeniranih.fajlovi[i].poslednjiRedniBroj;
            indeks = i;
            break;
        }
    }
    if(poslednjiObradjeni == -1){
        prviPut = 1;
    }
    pthread_mutex_unlock(&nizSkeniranih.mutex);

    FILE *f = fopen(putanja, "r");
    if(f == NULL){
        return;
    }

    char linija[MAX_LINIJA];
    long noviError = 0;
    long noviWarning = 0;
    long noviInfo = 0;
    long noveLinije = 0;
    long maxRedniBroj = poslednjiObradjeni;

    while(fgets(linija, sizeof(linija), f) != NULL){
        long redniBroj;
        char nivo[64];
        char poruka[1024];

        if(parsirajLog(linija, &redniBroj, nivo, poruka) == 0){
            continue;
        }
        if(redniBroj <= poslednjiObradjeni){
            continue;
        }

        noveLinije++;
        if(strcmp(nivo, "ERROR") == 0){
            noviError++;
        }else if(strcmp(nivo, "WARNING") == 0){
            noviWarning++;
        }else if(strcmp(nivo, "INFO") == 0){
            noviInfo++;
        }
        poruka_dodaj(poruka);

        if(redniBroj > maxRedniBroj){
            maxRedniBroj = redniBroj;
        }
    }
    fclose(f);

    pthread_mutex_lock(&nizSkeniranih.mutex);
    if(indeks >= 0){
        nizSkeniranih.fajlovi[indeks].poslednjiRedniBroj = maxRedniBroj;
    }
    pthread_mutex_unlock(&nizSkeniranih.mutex);

    pthread_mutex_lock(&statistika.mutex);
    if(prviPut == 1){
        statistika.ukupnoFajlova++;
    }
    statistika.ukupnoLinija += noveLinije;
    statistika.brojError += noviError;
    statistika.brojWarning += noviWarning;
    statistika.brojInfo += noviInfo;
    pthread_mutex_unlock(&statistika.mutex);
}

void *workerFunkcija(void *arg){
    (void) arg;
    char putanja[1024];
    while(radi){
        if(obradu_uzmi(putanja) == 0){
            break;
        }
        obradiFajl(putanja);
    }
    return NULL;
}

int proveriFajl(const char *putanja, time_t vreme){
    pthread_mutex_lock(&nizSkeniranih.mutex);

    for(int i = 0; i < nizSkeniranih.broj; i++){
        if(strcmp(nizSkeniranih.fajlovi[i].putanja, putanja) == 0){
            if(nizSkeniranih.fajlovi[i].vremeModifikacije < vreme){
                nizSkeniranih.fajlovi[i].vremeModifikacije = vreme;
                pthread_mutex_unlock(&nizSkeniranih.mutex);
                return 1;
            }
            pthread_mutex_unlock(&nizSkeniranih.mutex);
            return 0;
        }
    }

    if(nizSkeniranih.broj == nizSkeniranih.kapacitet){
        nizSkeniranih.kapacitet *= 2;
        nizSkeniranih.fajlovi = realloc(nizSkeniranih.fajlovi,
                                        nizSkeniranih.kapacitet * sizeof(SkeniraniFajl));
    }
    strcpy(nizSkeniranih.fajlovi[nizSkeniranih.broj].putanja, putanja);
    nizSkeniranih.fajlovi[nizSkeniranih.broj].vremeModifikacije = vreme;
    nizSkeniranih.fajlovi[nizSkeniranih.broj].poslednjiRedniBroj = -1;
    nizSkeniranih.broj++;

    pthread_mutex_unlock(&nizSkeniranih.mutex);
    return 1;
}

void *scannerFunkcija(void *arg){
    char *direktorijum = (char *) arg;

    while(radi){
        DIR *dir = opendir(direktorijum);
        if(dir == NULL){
            sleep(5);
            continue;
        }

        struct dirent *ulaz;
        while((ulaz = readdir(dir)) != NULL){
            char putanja[1024];
            snprintf(putanja, sizeof(putanja), "%s/%s", direktorijum, ulaz->d_name);

            struct stat info;
            if(stat(putanja, &info) != 0){
                continue;
            }
            if(!S_ISREG(info.st_mode)){
                continue;
            }

            if(proveriFajl(putanja, info.st_mtime) == 1){
                obradu_dodaj(putanja);
            }
        }
        closedir(dir);

        sleep(5);
    }
    return NULL;
}

static void ispisiRed(const char *tekst){
    printf("| %-36s |\n", tekst);
}

void ispisiStatistiku(void){
    pthread_mutex_lock(&statistika.mutex);
    long fajlovi = statistika.ukupnoFajlova;
    long linije = statistika.ukupnoLinija;
    long er = statistika.brojError;
    long wa = statistika.brojWarning;
    long in = statistika.brojInfo;
    pthread_mutex_unlock(&statistika.mutex);

    char red[128];

    for(int i = 0; i < 40; i++){
        printf("=");
    }
    printf("\n");
    snprintf(red, sizeof(red), "Ukupno procitanih log fajlova: %ld", fajlovi);
    ispisiRed(red);
    snprintf(red, sizeof(red), "Ukupno procitanih linija: %ld", linije);
    ispisiRed(red);
    snprintf(red, sizeof(red), "ERROR: %ld", er);
    ispisiRed(red);
    snprintf(red, sizeof(red), "WARNING: %ld", wa);
    ispisiRed(red);
    snprintf(red, sizeof(red), "INFO: %ld", in);
    ispisiRed(red);
    for(int i = 0; i < 40; i++){
        printf("=");
    }
    printf("\n");
}

void ispisiTop(int n){
    pthread_mutex_lock(&listaPoruka.mutex);

    int ukupno = listaPoruka.broj;
    LogPoruka *kopija = malloc(ukupno * sizeof(LogPoruka));
    for(int i = 0; i < ukupno; i++){
        kopija[i] = listaPoruka.poruke[i];
    }
    pthread_mutex_unlock(&listaPoruka.mutex);

    for(int i = 0; i < ukupno; i++){
        int maxIndeks = i;
        for(int j = i + 1; j < ukupno; j++){
            if(kopija[j].broj > kopija[maxIndeks].broj){
                maxIndeks = j;
            }
        }
        LogPoruka pomocna = kopija[i];
        kopija[i] = kopija[maxIndeks];
        kopija[maxIndeks] = pomocna;
    }

    if(n > ukupno){
        n = ukupno;
    }

    int maxSirina = 0;
    char redovi[n][1100];
    for(int i = 0; i < n; i++){
        snprintf(redovi[i], sizeof(redovi[i]), "%d. %s (%ld)",
                 i + 1, kopija[i].poruka, kopija[i].broj);
        int duzina = strlen(redovi[i]);
        if(duzina > maxSirina){
            maxSirina = duzina;
        }
    }

    for(int i = 0; i < maxSirina + 2; i++){
        printf("=");
    }
    printf("\n");
    for(int i = 0; i < n; i++){
        printf("|%-*s|\n", maxSirina, redovi[i]);
    }
    for(int i = 0; i < maxSirina + 2; i++){
        printf("=");
    }
    printf("\n");

    free(kopija);
}

void *watchFunkcija(void *arg){
    (void) arg;
    while(radi){
        if(watchAktivan){
            printf("\033[2J\033[H");
            ispisiStatistiku();
            fflush(stdout);
        }
        sleep(1);
    }
    return NULL;
}
