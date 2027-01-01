/* C1 instalator — the mode C1_INST_MAPA: the map of the disks (mapa.c). */
#ifndef C1_INST_MAPA_H
#define C1_INST_MAPA_H

/* The map of `n` disks (fd 5…) into the memfd of nadzorca's question (fd 4). 0 or C1_INST_BLAD_*. */
int mapa_zadanie(int n);

#endif
