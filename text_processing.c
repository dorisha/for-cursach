#include "text_processing.h"
#include "io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Проверка, является ли символ кириллической буквой (UTF-8) */
static int is_cyrillic_char(const char* str, size_t pos, size_t len) {
    if (pos + 1 >= len) {
        return 0;
    }
    unsigned char c1 = (unsigned char)str[pos];
    unsigned char c2 = (unsigned char)str[pos + 1];
    
    /* Кириллица в UTF-8: 0xD0 0x90-0xAF (А-Я) или 0xD1 0x80-0x8F (а-п) или 0xD0 0xB0-0xBF (р-я) */
    if (c1 == 0xD0) {
        if ((c2 >= 0x90 && c2 <= 0xAF) || (c2 >= 0xB0 && c2 <= 0xBF)) {
            return 1;
        }
    } else if (c1 == 0xD1) {
        if (c2 >= 0x80 && c2 <= 0x8F) {
            return 1;
        }
    }
    return 0;
}

/* Проверка, является ли символ '№' (UTF-8: 0xE2 0x84 0x96) */
static int is_numero_char(const char* str, size_t pos, size_t len) {
    if (pos + 2 >= len) {
        return 0;
    }
    unsigned char c1 = (unsigned char)str[pos];
    unsigned char c2 = (unsigned char)str[pos + 1];
    unsigned char c3 = (unsigned char)str[pos + 2];
    
    return (c1 == 0xE2 && c2 == 0x84 && c3 == 0x96);
}

/* Декодирование UTF-8 в кодовую точку (до U+10FFFF). Возвращает длину в байтах или 0 при ошибке. */
static size_t utf8_decode(const char* str, size_t pos, size_t len, unsigned int* codepoint) {
    if (pos >= len) {
        return 0;
    }
    unsigned char b1 = (unsigned char)str[pos];
    if ((b1 & 0x80) == 0) {
        *codepoint = b1;
        return 1;
    }
    if ((b1 & 0xE0) == 0xC0) {
        if (pos + 1 >= len) return 0;
        unsigned char b2 = (unsigned char)str[pos + 1];
        if ((b2 & 0xC0) != 0x80) return 0;
        *codepoint = ((b1 & 0x1F) << 6) | (b2 & 0x3F);
        return 2;
    }
    if ((b1 & 0xF0) == 0xE0) {
        if (pos + 2 >= len) return 0;
        unsigned char b2 = (unsigned char)str[pos + 1];
        unsigned char b3 = (unsigned char)str[pos + 2];
        if ((b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return 0;
        *codepoint = ((b1 & 0x0F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
        return 3;
    }
    if ((b1 & 0xF8) == 0xF0) {
        if (pos + 3 >= len) return 0;
        unsigned char b2 = (unsigned char)str[pos + 1];
        unsigned char b3 = (unsigned char)str[pos + 2];
        unsigned char b4 = (unsigned char)str[pos + 3];
        if ((b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80 || (b4 & 0xC0) != 0x80) return 0;
        *codepoint = ((b1 & 0x07) << 18) | ((b2 & 0x3F) << 12) | ((b3 & 0x3F) << 6) | (b4 & 0x3F);
        return 4;
    }
    return 0;
}

/* Приведение кодовой точки к нижнему регистру для ASCII и кириллицы */
static unsigned int to_lower_codepoint(unsigned int cp) {
    /* ASCII латиница */
    if (cp >= 'A' && cp <= 'Z') {
        return cp + 32;
    }
    /* Кириллица А-Я */
    if (cp >= 0x410 && cp <= 0x42F) {
        return cp + 0x20; /* а-я */
    }
    /* Ё */
    if (cp == 0x401) {
        return 0x451;
    }
    return cp;
}

struct SortItem {
    size_t index;
    int latin_count;
};

struct WordView {
    const char* ptr;
    size_t len;
};

/* Компаратор для стабильной сортировки по количеству латинских букв */
static int sort_by_latin_cmp(const void* a, const void* b) {
    const struct SortItem* s1 = (const struct SortItem*)a;
    const struct SortItem* s2 = (const struct SortItem*)b;
    if (s1->latin_count > s2->latin_count) return -1;
    if (s1->latin_count < s2->latin_count) return 1;
    /* Сохраняем порядок вхождения */
    if (s1->index < s2->index) return -1;
    if (s1->index > s2->index) return 1;
    return 0;
}

/* Сравнение предложений без учета регистра (ASCII + кириллица), учитывая наличие разделителя */
int compare_sentences_case_insensitive(const struct Sentence* s1, const struct Sentence* s2) {
    if (!s1 || !s2 || !s1->data || !s2->data) {
        return 0;
    }
    
    /* Общая длина с учетом разделителя (если есть) */
    size_t total1 = s1->length + (s1->has_delimiter ? 1 : 0);
    size_t total2 = s2->length + (s2->has_delimiter ? 1 : 0);
    
    size_t p1 = 0;
    size_t p2 = 0;
    while (p1 < total1 && p2 < total2) {
        unsigned int cp1 = 0;
        unsigned int cp2 = 0;
        size_t l1, l2;

        if (p1 == s1->length && s1->has_delimiter) {
            cp1 = (unsigned char)s1->delimiter;
            l1 = 1;
        } else {
            l1 = utf8_decode(s1->data, p1, s1->length, &cp1);
        }
        if (p2 == s2->length && s2->has_delimiter) {
            cp2 = (unsigned char)s2->delimiter;
            l2 = 1;
        } else {
            l2 = utf8_decode(s2->data, p2, s2->length, &cp2);
        }
        if (l1 == 0 || l2 == 0) {
            return 0;
        }
        cp1 = to_lower_codepoint(cp1);
        cp2 = to_lower_codepoint(cp2);
        if (cp1 != cp2) {
            return 0;
        }
        p1 += l1;
        p2 += l2;
    }
    return (p1 == total1 && p2 == total2);
}

/* Удаление дубликатов предложений */
void remove_duplicate_sentences(struct Text* text) {
    if (!text || text->count == 0) {
        return;
    }
    
    struct Text unique_text;
    init_text(&unique_text);
    
    for (size_t i = 0; i < text->count; ++i) {
        int is_duplicate = 0;
        for (size_t j = 0; j < unique_text.count; ++j) {
            if (compare_sentences_case_insensitive(&text->sentences[i], &unique_text.sentences[j])) {
                is_duplicate = 1;
                break;
            }
        }
        if (!is_duplicate) {
            add_sentence_to_text(&unique_text, &text->sentences[i]);
        }
    }
    
    free_text(text);
    *text = unique_text;
}

/* Получить следующий символ UTF-8 и его длину в байтах */
static size_t get_utf8_char(const char* str, size_t pos, size_t len, unsigned char* bytes) {
    if (pos >= len) {
        return 0;
    }
    
    unsigned char c = (unsigned char)str[pos];
    
    /* Однобайтовый символ (ASCII) */
    if ((c & 0x80) == 0) {
        bytes[0] = c;
        return 1;
    }
    
    /* Двухбайтовый символ (кириллица) */
    if ((c & 0xE0) == 0xC0 && pos + 1 < len) {
        bytes[0] = c;
        bytes[1] = (unsigned char)str[pos + 1];
        return 2;
    }
    
    /* Трехбайтовый символ (например, '№') */
    if ((c & 0xF0) == 0xE0 && pos + 2 < len) {
        bytes[0] = c;
        bytes[1] = (unsigned char)str[pos + 1];
        bytes[2] = (unsigned char)str[pos + 2];
        return 3;
    }
    
    /* Четырехбайтовый символ */
    if ((c & 0xF8) == 0xF0 && pos + 3 < len) {
        bytes[0] = c;
        bytes[1] = (unsigned char)str[pos + 1];
        bytes[2] = (unsigned char)str[pos + 2];
        bytes[3] = (unsigned char)str[pos + 3];
        return 4;
    }
    
    return 1; /* По умолчанию один байт */
}

/* Сравнение двух символов UTF-8 без учета регистра */
static int compare_utf8_chars(const unsigned char* char1, size_t len1, 
                               const unsigned char* char2, size_t len2) {
    /* Если длины разные, символы разные */
    if (len1 != len2) {
        return 0;
    }
    
    /* Для однобайтовых символов сравниваем с учетом регистра */
    if (len1 == 1) {
        return tolower(char1[0]) == tolower(char2[0]);
    }
    
    /* Для многобайтовых символов сравниваем все байты */
    size_t i;
    for (i = 0; i < len1; ++i) {
        if (char1[i] != char2[i]) {
            return 0;
        }
    }
    
    return 1;
}

/* Найти начало последнего символа UTF-8 в строке */
static size_t find_last_utf8_char_start(const char* str, size_t end_pos) {
    if (end_pos == 0) {
        return 0;
    }
    
    /* Ищем начало символа UTF-8, начиная с конца */
    size_t pos = end_pos - 1;
    
    /* Если это однобайтовый символ (ASCII) */
    if (((unsigned char)str[pos] & 0x80) == 0) {
        return pos;
    }
    
    /* Ищем начало многобайтового символа */
    /* В UTF-8 байты символа начинаются с битовой маски 11xxxxxx (0xC0) */
    /* Промежуточные байты имеют маску 10xxxxxx (0x80) */
    while (pos > 0 && ((unsigned char)str[pos] & 0xC0) == 0x80) {
        pos--;
    }
    
    return pos;
}

/* Проверка, является ли слово палиндромом */
int is_palindrome(const char* word, size_t len) {
    if (len == 0) {
        return 0;
    }
    
    size_t start_pos = 0;
    size_t end_pos = len;
    
    unsigned char start_char[4];
    unsigned char end_char[4];
    
    while (start_pos < end_pos) {
        /* Получить символ в начале */
        size_t start_len = get_utf8_char(word, start_pos, len, start_char);
        if (start_len == 0) {
            break;
        }
        
        /* Найти начало последнего символа */
        size_t last_char_start = find_last_utf8_char_start(word, end_pos);
        if (last_char_start < start_pos) {
            break;
        }
        
        /* Получить символ в конце */
        size_t end_len = get_utf8_char(word, last_char_start, len, end_char);
        if (end_len == 0) {
            break;
        }
        
        /* Сравнить символы */
        if (!compare_utf8_chars(start_char, start_len, end_char, end_len)) {
            return 0;
        }
        
        start_pos += start_len;
        end_pos = last_char_start;
    }
    
    return 1;
}

/* Разбиение предложения на слова по правилам задачи */
static size_t split_sentence_to_words(const struct Sentence* sentence, struct WordView** out_words) {
    *out_words = NULL;
    if (!sentence || !sentence->data || sentence->length == 0) {
        return 0;
    }

    const char* str = sentence->data;
    size_t len = sentence->length;

    struct WordView* words = NULL;
    size_t count = 0;
    size_t capacity = 0;

    size_t word_start = 0;
    int in_word = 0;

    for (size_t j = 0; j < len; ) {
        char c = str[j];
        int is_word_char = 0;
        size_t char_len = 1;

        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '@' || c == '"' || c == '$' || c == '#' ||
            c == '%' || c == '^' || c == '*' ||
            c == '_' || c == '-') {
            is_word_char = 1;
        } else if (is_cyrillic_char(str, j, len)) {
            is_word_char = 1;
            char_len = 2;
        } else if (is_numero_char(str, j, len)) {
            is_word_char = 1;
            char_len = 3;
        } else if ((unsigned char)c >= 0x80) {
            /* Байт продолжения многобайтового символа, пропускаем */
            j += 1;
            continue;
        }

        if (is_word_char && !in_word) {
            word_start = j;
            in_word = 1;
        } else if (!is_word_char && in_word) {
            size_t word_len = j - word_start;
            if (word_len > 0) {
                if (count >= capacity) {
                    size_t new_capacity = capacity == 0 ? 4 : capacity * 2;
                    struct WordView* new_words =
                        (struct WordView*)realloc(words, new_capacity * sizeof(struct WordView));
                    if (!new_words) {
                        free(words);
                        *out_words = NULL;
                        return 0;
                    }
                    words = new_words;
                    capacity = new_capacity;
                }
                words[count].ptr = str + word_start;
                words[count].len = word_len;
                count++;
            }
            in_word = 0;
        }

        j += char_len;
    }

    if (in_word) {
        size_t word_len = len - word_start;
        if (word_len > 0) {
            if (count >= capacity) {
                size_t new_capacity = capacity == 0 ? 4 : capacity * 2;
                struct WordView* new_words =
                    (struct WordView*)realloc(words, new_capacity * sizeof(struct WordView));
                if (!new_words) {
                    free(words);
                    *out_words = NULL;
                    return 0;
                }
                words = new_words;
                capacity = new_capacity;
            }
            words[count].ptr = str + word_start;
            words[count].len = word_len;
            count++;
        }
    }

    *out_words = words;
    return count;
}

/* Лексикографическое сравнение слов без учета регистра (ASCII + кириллица) */
static int compare_wordviews_case_insensitive(const void* a, const void* b) {
    const struct WordView* w1 = (const struct WordView*)a;
    const struct WordView* w2 = (const struct WordView*)b;

    const char* s1 = w1->ptr;
    const char* s2 = w2->ptr;
    size_t len1 = w1->len;
    size_t len2 = w2->len;

    size_t p1 = 0;
    size_t p2 = 0;

    while (p1 < len1 && p2 < len2) {
        unsigned int cp1 = 0;
        unsigned int cp2 = 0;
        size_t l1 = utf8_decode(s1, p1, len1, &cp1);
        size_t l2 = utf8_decode(s2, p2, len2, &cp2);

        if (l1 == 0 || l2 == 0) {
            break;
        }

        cp1 = to_lower_codepoint(cp1);
        cp2 = to_lower_codepoint(cp2);

        if (cp1 < cp2) return -1;
        if (cp1 > cp2) return 1;

        p1 += l1;
        p2 += l2;
    }

    /* Если один из слов ещё не закончился, более длинное слово считается больше */
    if (p1 == len1 && p2 == len2) {
        return 0;
    }
    if (p1 == len1) {
        return -1;
    }
    if (p2 == len2) {
        return 1;
    }

    /* На случай ошибок декодирования сравниваем оставшиеся байты с учетом ASCII-регистра */
    size_t remaining1 = len1 - p1;
    size_t remaining2 = len2 - p2;
    size_t min_rem = remaining1 < remaining2 ? remaining1 : remaining2;

    for (size_t i = 0; i < min_rem; ++i) {
        unsigned char c1 = (unsigned char)s1[p1 + i];
        unsigned char c2 = (unsigned char)s2[p2 + i];
        unsigned char lc1 = (unsigned char)tolower(c1);
        unsigned char lc2 = (unsigned char)tolower(c2);
        if (lc1 < lc2) return -1;
        if (lc1 > lc2) return 1;
    }

    if (remaining1 == remaining2) return 0;
    return (remaining1 < remaining2) ? -1 : 1;
}

/* Стабильная сортировка предложений по количеству латинских букв */
void sort_by_latin_count(struct Text* text) {
    if (!text || text->count == 0) {
        return;
    }
    
    size_t n = text->count;
    struct SortItem* items = (struct SortItem*)malloc(n * sizeof(struct SortItem));
    if (!items) {
        return;
    }
    
    for (size_t i = 0; i < n; ++i) {
        items[i].index = i;
        items[i].latin_count = count_latin_letters(&text->sentences[i]);
    }
    
    /* Сортировка: по убыванию латинских букв, при равенстве сохраняем исходный порядок (index) */
    qsort(items, n, sizeof(struct SortItem), sort_by_latin_cmp);
    
    struct Sentence* reordered = (struct Sentence*)malloc(n * sizeof(struct Sentence));
    if (!reordered) {
        free(items);
        return;
    }
    
    for (size_t i = 0; i < n; ++i) {
        reordered[i] = text->sentences[items[i].index];
    }
    
    free(text->sentences);
    text->sentences = reordered;
    
    free(items);
}

/* Функция 1: Проверка палиндромов */
void check_palindromes(const struct Text* text) {
    if (!text) {
        return;
    }
    
    for (size_t i = 0; i < text->count; ++i) {
        const struct Sentence* sentence = &text->sentences[i];
        if (!sentence->data) {
            continue;
        }
        
        int all_palindromes = 1;
        int no_palindromes = 1;
        int word_count = 0;
        
        /* Разбить предложение на слова */
        const char* str = sentence->data;
        size_t len = sentence->length;
        
        size_t word_start = 0;
        int in_word = 0;
        
        for (size_t j = 0; j < len; ) {
            char c = str[j];
            int is_word_char = 0;
            size_t char_len = 1; /* Длина текущего символа в байтах */
            
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') ||
                c == '@' || c == '"' || c == '$' || c == '#' || 
                c == '%' || c == '^' || c == '*' || 
                c == '_' || c == '-') {
                is_word_char = 1;
            } else if (is_cyrillic_char(str, j, len)) {
                is_word_char = 1;
                char_len = 2; /* Кириллический символ занимает 2 байта */
            } else if (is_numero_char(str, j, len)) {
                is_word_char = 1;
                char_len = 3; /* Символ '№' занимает 3 байта */
            } else if ((unsigned char)c >= 0x80) {
                /* Это байт продолжения многобайтового символа, пропускаем его */
                char_len = 1;
                j += char_len;
                continue;
            }
            
            if (is_word_char && !in_word) {
                word_start = j;
                in_word = 1;
            } else if (!is_word_char && in_word) {
                size_t word_len = j - word_start;
                if (word_len > 0) {
                    word_count++;
                    int is_pal = is_palindrome(str + word_start, word_len);
                    if (is_pal) {
                        no_palindromes = 0;
                    } else {
                        all_palindromes = 0;
                    }
                }
                in_word = 0;
            }
            
            j += char_len;
        }
        
        /* Обработать последнее слово, если предложение заканчивается словом */
        if (in_word) {
            size_t word_len = len - word_start;
            if (word_len > 0) {
                word_count++;
                int is_pal = is_palindrome(str + word_start, word_len);
                if (is_pal) {
                    no_palindromes = 0;
                } else {
                    all_palindromes = 0;
                }
            }
        }
        
        if (word_count == 0) {
            /* Если нет слов, выводим "Кто-то потерял все палиндромы." */
            printf("Кто-то потерял все палиндромы.");
        } else if (all_palindromes && !no_palindromes) {
            printf("Палиндромы на месте!");
        } else if (no_palindromes) {
            printf("Кто-то потерял все палиндромы.");
        } else {
            printf("Чего-то не хватает.");
        }
        
        if (i < text->count - 1) {
            printf("\n");
        }
    }
}

/* Функция 2: Замена специальных символов */
void replace_special_symbols(struct Text* text) {
    if (!text) {
        return;
    }
    
    const char* replacement = ">special symbol<";
    size_t replacement_len = strlen(replacement);
    
    for (size_t i = 0; i < text->count; ++i) {
        struct Sentence* sentence = &text->sentences[i];
        if (!sentence->data) {
            continue;
        }
        
        /* Подсчитать количество специальных символов в тексте предложения */
        size_t special_count = 0;
        for (size_t j = 0; j < sentence->length; ++j) {
            char c = sentence->data[j];
            if (c == '*' || c == '$' || c == '#' || 
                c == '@' || c == '.' || c == ',' || c == ';') {
                special_count++;
            } else if (is_numero_char(sentence->data, j, sentence->length)) {
                special_count++;
                j += 2; /* Пропустить оставшиеся 2 байта символа '№' */
            }
        }

        /* Учесть разделитель предложения: точка, запятая, точка с запятой тоже заменяются */
        size_t delimiter_extra = 0;
        int delimiter_is_special = 0;
        if (sentence->has_delimiter) {
            if (sentence->delimiter == '.' || sentence->delimiter == ',' || sentence->delimiter == ';') {
                delimiter_is_special = 1;
                delimiter_extra = replacement_len;
            } else {
                delimiter_extra = 1; /* '!' или '?' оставляем как есть */
            }
        }

        if (special_count == 0 && delimiter_extra == (sentence->has_delimiter ? 1 : 0)) {
            /* Нет спецсимволов и нет точки-делимитера для замены */
            continue;
        }
        
        /* Вычислить новую длину */
        size_t new_length = sentence->length - special_count + special_count * replacement_len + delimiter_extra;
        char* new_data = (char*)malloc(new_length + 1);
        if (!new_data) {
            continue;
        }
        
        size_t new_pos = 0;
        for (size_t j = 0; j < sentence->length; ++j) {
            char c = sentence->data[j];
            if (c == '*' || c == '$' || c == '#' || 
                c == '@' || c == '.' || c == ',' || c == ';') {
                memcpy(new_data + new_pos, replacement, replacement_len);
                new_pos += replacement_len;
            } else if (is_numero_char(sentence->data, j, sentence->length)) {
                memcpy(new_data + new_pos, replacement, replacement_len);
                new_pos += replacement_len;
                j += 2; /* Пропустить оставшиеся 2 байта символа '№' */
            } else {
                new_data[new_pos++] = c;
            }
        }

        /* Добавить разделитель, если есть */
        if (sentence->has_delimiter) {
            if (delimiter_is_special) {
                memcpy(new_data + new_pos, replacement, replacement_len);
                new_pos += replacement_len;
            } else {
                new_data[new_pos++] = sentence->delimiter;
            }
        }

        new_data[new_pos] = '\0';
        
        free(sentence->data);
        sentence->data = new_data;
        sentence->length = new_length;
        sentence->capacity = new_length + 1;
        sentence->has_delimiter = 0;
        sentence->delimiter = 0;
    }
    
    /* Вывод без добавления переносов строк и без дополнительных изменений текста */
    for (size_t i = 0; i < text->count; ++i) {
        fputs(text->sentences[i].data, stdout);
    }
}

/* Подсчет латинских букв в предложении */
int count_latin_letters(const struct Sentence* sentence) {
    if (!sentence || !sentence->data) {
        return 0;
    }
    
    int count = 0;
    for (size_t i = 0; i < sentence->length; ++i) {
        char c = sentence->data[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            count++;
        }
    }
    
    return count;
}

/* Функция 3: Сортировка по количеству латинских букв */
/* Реализована в main.c с использованием qsort */

/* Проверка, есть ли в предложении слово со смешанными алфавитами */
int has_mixed_alphabet(const struct Sentence* sentence) {
    if (!sentence || !sentence->data) {
        return 0;
    }
    
    const char* str = sentence->data;
    size_t len = sentence->length;
    
    int in_word = 0;
    int has_latin = 0;
    int has_cyrillic = 0;
    
    for (size_t j = 0; j < len; ) {
        char c = str[j];
        int is_word_char = 0;
        size_t char_len = 1;
        
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '@' || c == '"' || c == '$' || c == '#' || 
            c == '%' || c == '^' || c == '*' || 
            c == '_' || c == '-') {
            is_word_char = 1;
        } else if (is_cyrillic_char(str, j, len)) {
            is_word_char = 1;
            char_len = 2; /* Кириллица UTF-8 */
        } else if (is_numero_char(str, j, len)) {
            is_word_char = 1;
            char_len = 3;
        } else if ((unsigned char)c >= 0x80) {
            /* Байт продолжения, пропускаем */
            char_len = 1;
            j += char_len;
            continue;
        }
        
        if (is_word_char && !in_word) {
            in_word = 1;
            has_latin = 0;
            has_cyrillic = 0;
        } else if (!is_word_char && in_word) {
            if (has_latin && has_cyrillic) {
                return 1;
            }
            in_word = 0;
            has_latin = 0;
            has_cyrillic = 0;
        }
        
        if (in_word) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
                has_latin = 1;
            } else if (is_cyrillic_char(str, j, len)) {
                has_cyrillic = 1;
            }
            if (has_latin && has_cyrillic) {
                return 1;
            }
        }
        
        j += char_len;
    }
    
    if (in_word && has_latin && has_cyrillic) {
        return 1;
    }
    
    return 0;
}

/* Функция 4: Удаление предложений со смешанными алфавитами */
void remove_mixed_alphabet_sentences(struct Text* text) {
    if (!text || text->count == 0) {
        return;
    }
    
    struct Text filtered_text;
    init_text(&filtered_text);
    
    for (size_t i = 0; i < text->count; ++i) {
        if (!has_mixed_alphabet(&text->sentences[i])) {
            add_sentence_to_text(&filtered_text, &text->sentences[i]);
        }
    }
    
    free_text(text);
    *text = filtered_text;
    
    print_text(text);
}

/* Функция 8: Поиск пар предложений с одинаковым набором слов (без учета регистра) */
void find_sentence_pairs_with_same_words(const struct Text* text) {
    if (!text || text->count < 2) {
        return;
    }

    size_t n = text->count;
    struct WordView** sentence_words = (struct WordView**)malloc(n * sizeof(struct WordView*));
    size_t* word_counts = (size_t*)malloc(n * sizeof(size_t));

    if (!sentence_words || !word_counts) {
        free(sentence_words);
        free(word_counts);
        return;
    }

    for (size_t i = 0; i < n; ++i) {
        sentence_words[i] = NULL;
        word_counts[i] = split_sentence_to_words(&text->sentences[i], &sentence_words[i]);
        if (word_counts[i] > 1 && sentence_words[i]) {
            qsort(sentence_words[i], word_counts[i], sizeof(struct WordView), compare_wordviews_case_insensitive);
        }
    }

    int printed_any = 0;

    for (size_t i = 0; i < n; ++i) {
        if (word_counts[i] == 0 || !sentence_words[i]) {
            continue;
        }
        for (size_t j = i + 1; j < n; ++j) {
            if (word_counts[i] != word_counts[j] || !sentence_words[j]) {
                continue;
            }

            int equal = 1;
            for (size_t k = 0; k < word_counts[i]; ++k) {
                if (compare_wordviews_case_insensitive(&sentence_words[i][k], &sentence_words[j][k]) != 0) {
                    equal = 0;
                    break;
                }
            }

            if (equal) {
                if (printed_any) {
                    printf("\n");
                }
                /* Выводим предложения без конечного разделителя, разделенные ' ::: ', затем точка в конце. */
                printf("%s ::: %s.", text->sentences[i].data, text->sentences[j].data);
                printed_any = 1;
            }
        }
    }

    for (size_t i = 0; i < n; ++i) {
        free(sentence_words[i]);
    }
    free(sentence_words);
    free(word_counts);
}

