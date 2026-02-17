#ifndef IO_H
#define IO_H

#include "structures.h"

/* Чтение текста до двух подряд идущих '\n' */
int read_text(struct Text* text);

/* Вывод текста */
void print_text(const struct Text* text);

/* Вывод одного предложения */
void print_sentence(const struct Sentence* sentence);

#endif /* IO_H */

