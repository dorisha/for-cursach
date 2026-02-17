#ifndef STRUCTURES_H
#define STRUCTURES_H

#include <stddef.h>

struct Sentence {
    char* data;
    size_t length;
    size_t capacity;
    char delimiter;      /* '.', '!', '?', or 0 if none */
    int has_delimiter;   /* 1 if delimiter is present */
};

struct Text {
    struct Sentence* sentences;
    size_t count;
    size_t capacity;
};

/* Инициализация и освобождение */
void init_sentence(struct Sentence* sentence);
void free_sentence(struct Sentence* sentence);
void init_text(struct Text* text);
void free_text(struct Text* text);

/* Добавление предложений */
void add_sentence_to_text(struct Text* text, const struct Sentence* sentence);

#endif /* STRUCTURES_H */

