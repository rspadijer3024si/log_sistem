#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "log_sistem.h"

static pthread_t scannerNiti[1024];
static int brojScannerNiti = 0;
static char *scannerDirektorijumi[1024];

static pthread_t workerNiti[BROJ_WORKERA];
static pthread_t watchNit;

void dodajDirektorijum(const char *dir){
    char *kopija = malloc(strlen(dir) + 1);
    strcpy(kopija, dir);
    scannerDirektorijumi[brojScannerNiti] = kopija;
    pthread_create(&scannerNiti[brojScannerNiti], NULL, scannerFunkcija, kopija);
    brojScannerNiti++;
}

int main(void){
    inicijalizujStrukture();

    for(int i = 0; i < BROJ_WORKERA; i++){
        pthread_create(&workerNiti[i], NULL, workerFunkcija, NULL);
    }
    pthread_create(&watchNit, NULL, watchFunkcija, NULL);

    char linija[1100];
    while(radi){
        if(fgets(linija, sizeof(linija), stdin) == NULL){
            break;
        }

        int duzina = strlen(linija);
        if(duzina > 0 && linija[duzina - 1] == '\n'){
            linija[duzina - 1] = '\0';
        }

        if(strncmp(linija, "add ", 4) == 0){
            dodajDirektorijum(linija + 4);
        }else if(strcmp(linija, "stats") == 0){
            ispisiStatistiku();
        }else if(strncmp(linija, "top ", 4) == 0){
            int n = atoi(linija + 4);
            if(n > 0){
                ispisiTop(n);
            }
        }else if(strcmp(linija, "watch") == 0){
            watchAktivan = 1;
            char bafer[128];
            while(fgets(bafer, sizeof(bafer), stdin) != NULL){
            }
            watchAktivan = 0;
            clearerr(stdin);
            printf("\n");
        }else if(strcmp(linija, "stop") == 0){
            break;
        }else if(strcmp(linija, "noscanner") == 0){
            printf("Broj skener niti: %d\n", brojScannerNiti);
        }
    }

    radi = 0;

    pthread_mutex_lock(&nizZaObradu.mutex);
    pthread_cond_broadcast(&nizZaObradu.imaFajlova);
    pthread_cond_broadcast(&nizZaObradu.imaMesta);
    pthread_mutex_unlock(&nizZaObradu.mutex);

    for(int i = 0; i < BROJ_WORKERA; i++){
        pthread_join(workerNiti[i], NULL);
    }
    for(int i = 0; i < brojScannerNiti; i++){
        pthread_join(scannerNiti[i], NULL);
    }
    pthread_join(watchNit, NULL);

    free(nizSkeniranih.fajlovi);
    free(listaPoruka.poruke);
    for(int i = 0; i < brojScannerNiti; i++){
        free(scannerDirektorijumi[i]);
    }

    return 0;
}
