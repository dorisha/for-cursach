#include "io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int read_text(struct Text* text) {
    init_text(text);
    
    char* buffer = NULL;
    size_t buffer_size = 0;
    size_t buffer_capacity = 1024;
    
    buffer = (char*)malloc(buffer_capacity);
    if (!buffer) {
        return -1;
    }
    
    int consecutive_newlines = 0;
    int c;
    
    while ((c = getchar()) != EOF) {
        if (c == '\n') {
            consecutive_newlines++;
            if (consecutive_newlines >= 2) {
                break;
            }
        } else {
            consecutive_newlines = 0;
        }
        
        if (buffer_size + 1 >= buffer_capacity) {
            buffer_capacity *= 2;
            char* new_buffer = (char*)realloc(buffer, buffer_capacity);
            if (!new_buffer) {
                free(buffer);
                return -1;
            }
            buffer = new_buffer;
        }
        
        buffer[buffer_size++] = c;
    }
    
    if (buffer_size == 0) {
        free(buffer);
        return -1;
    }
    
    buffer[buffer_size] = '\0';
    
    /* Парсинг предложений */
    size_t start = 0;
    for (size_t i = 0; i <= buffer_size; ++i) {
        char c = (i < buffer_size) ? buffer[i] : '\0';
        if (c == '.' || c == '!' || c == '?' || c == '\0') {
            if (i > start) {
                /* Включить разделитель в предложение, если это не конец буфера */
                size_t end_pos = i;
                char delimiter_char = 0;
                if (c == '.' || c == '!' || c == '?') {
                    delimiter_char = c;
                }
                
                /* Пропустить ведущие пробелы/переносы внутри предложения */
                size_t actual_start = start;
                while (actual_start < end_pos &&
                       (buffer[actual_start] == ' ' || buffer[actual_start] == '\t' ||
                        buffer[actual_start] == '\n' || buffer[actual_start] == '\r')) {
                    actual_start++;
                }
                /* Убрать хвостовые пробелы/переносы */
                size_t actual_end = end_pos;
                while (actual_end > actual_start &&
                       (buffer[actual_end - 1] == ' ' || buffer[actual_end - 1] == '\t' ||
                        buffer[actual_end - 1] == '\n' || buffer[actual_end - 1] == '\r')) {
                    actual_end--;
                }
                
                /* Проверить, есть ли в предложении хотя бы один символ слова */
                int has_word_char = 0;
                size_t k;
                for (k = actual_start; k < actual_end; ++k) {
                    unsigned char ch = (unsigned char)buffer[k];
                    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                        (ch >= '0' && ch <= '9') ||
                        ch == '@' || ch == '"' || ch == '$' || ch == '#' || 
                        ch == '%' || ch == '^' || ch == '*' || 
                        ch == '_' || ch == '-') {
                        has_word_char = 1;
                        break;
                    } else if (k + 1 < end_pos) {
                        unsigned char c1 = (unsigned char)buffer[k];
                        unsigned char c2 = (unsigned char)buffer[k + 1];
                        if ((c1 == 0xD0 && ((c2 >= 0x90 && c2 <= 0xAF) || (c2 >= 0xB0 && c2 <= 0xBF))) ||
                            (c1 == 0xD1 && (c2 >= 0x80 && c2 <= 0x8F))) {
                            has_word_char = 1;
                            break;
                        }
                        if (k + 2 < actual_end && c1 == 0xE2 && c2 == 0x84 && (unsigned char)buffer[k + 2] == 0x96) {
                            has_word_char = 1;
                            break;
                        }
                    }
                }
                
                if (has_word_char && actual_end > actual_start) {
                    struct Sentence sentence;
                    init_sentence(&sentence);
                    
                    size_t len = actual_end - actual_start;
                    sentence.length = len;
                    sentence.capacity = len + 1;
                    sentence.data = (char*)malloc(sentence.capacity);
                    if (sentence.data) {
                        memcpy(sentence.data, buffer + actual_start, len);
                        sentence.data[len] = '\0';
                        sentence.has_delimiter = delimiter_char != 0;
                        sentence.delimiter = delimiter_char;
                        add_sentence_to_text(text, &sentence);
                        free_sentence(&sentence);
                    }
                }
            }
            start = i + 1;
        }
    }
    
    free(buffer);
    return text->count > 0 ? 0 : -1;
}

void print_sentence(const struct Sentence* sentence) {
    if (sentence && sentence->data) {
        printf("%s", sentence->data);
        if (sentence->has_delimiter) {
            printf("%c", sentence->delimiter);
        }
    }
}

void print_text(const struct Text* text) {
    if (!text) {
        return;
    }
    
    for (size_t i = 0; i < text->count; ++i) {
        print_sentence(&text->sentences[i]);
        if (i < text->count - 1) {
            printf("\n");
        }
    }
}

