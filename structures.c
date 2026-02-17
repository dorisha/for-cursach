#include "structures.h"
#include <stdlib.h>
#include <string.h>

void init_sentence(struct Sentence* sentence) {
    sentence->data = NULL;
    sentence->length = 0;
    sentence->capacity = 0;
    sentence->delimiter = 0;
    sentence->has_delimiter = 0;
}

void free_sentence(struct Sentence* sentence) {
    if (sentence->data) {
        free(sentence->data);
        sentence->data = NULL;
    }
    sentence->length = 0;
    sentence->capacity = 0;
    sentence->delimiter = 0;
    sentence->has_delimiter = 0;
}

void init_text(struct Text* text) {
    text->sentences = NULL;
    text->count = 0;
    text->capacity = 0;
}

void free_text(struct Text* text) {
    if (text->sentences) {
        size_t i;
        for (i = 0; i < text->count; ++i) {
            free_sentence(&text->sentences[i]);
        }
        free(text->sentences);
        text->sentences = NULL;
    }
    text->count = 0;
    text->capacity = 0;
}

void add_sentence_to_text(struct Text* text, const struct Sentence* sentence) {
    if (text->count >= text->capacity) {
        size_t new_capacity = text->capacity == 0 ? 1 : text->capacity * 2;
        struct Sentence* new_sentences = (struct Sentence*)realloc(text->sentences, new_capacity * sizeof(struct Sentence));
        if (!new_sentences) {
            return;
        }
        text->sentences = new_sentences;
        text->capacity = new_capacity;
    }
    
    init_sentence(&text->sentences[text->count]);
    text->sentences[text->count].length = sentence->length;
    text->sentences[text->count].capacity = sentence->length + 1;
    text->sentences[text->count].data = (char*)malloc(text->sentences[text->count].capacity);
    if (text->sentences[text->count].data) {
        memcpy(text->sentences[text->count].data, sentence->data, sentence->length);
        text->sentences[text->count].data[text->sentences[text->count].length] = '\0';
    }
    text->sentences[text->count].delimiter = sentence->delimiter;
    text->sentences[text->count].has_delimiter = sentence->has_delimiter;
    text->count++;
}

