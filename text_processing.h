#ifndef TEXT_PROCESSING_H
#define TEXT_PROCESSING_H

#include "structures.h"

/* Удаление дубликатов предложений (без учета регистра) */
void remove_duplicate_sentences(struct Text* text);

/* Функция 1: Проверка палиндромов */
void check_palindromes(const struct Text* text);

/* Функция 2: Замена специальных символов */
void replace_special_symbols(struct Text* text);

/* Функция 3: Сортировка по количеству латинских букв (стабильная) */
void sort_by_latin_count(struct Text* text);

/* Функция 4: Удаление предложений со смешанными алфавитами */
void remove_mixed_alphabet_sentences(struct Text* text);

/* Функция 8: Поиск пар предложений с одинаковым набором слов */
void find_sentence_pairs_with_same_words(const struct Text* text);

/* Вспомогательные функции */
int compare_sentences_case_insensitive(const struct Sentence* s1, const struct Sentence* s2);
int count_latin_letters(const struct Sentence* sentence);
int is_palindrome(const char* word, size_t len);
int has_mixed_alphabet(const struct Sentence* sentence);

#endif /* TEXT_PROCESSING_H */

