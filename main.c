#include <stdio.h>
#include <stdlib.h>
#include "structures.h"
#include "io.h"
#include "text_processing.h"

void print_help() {
    printf("0 - вывод текста после первичной обязательной обработки (удаление дубликатов)\n");
    printf("1 - для каждого предложения вывести информацию о палиндромах\n");
    printf("2 - заменить все специальные символы (№*$#@.,;) на подстроку \">special symbol<\"\n");
    printf("3 - отсортировать предложения по уменьшению количества латинских букв\n");
    printf("4 - удалить все предложения в которых в одном слове встречаются латинские и кириллические буквы\n");
    printf("5 - вывод справки о функциях\n");
    printf("8 - среди всех предложений найти пары с одинаковым набором слов\n");
}

int main() {
    /* Вывод информации о варианте и авторе */
    printf("Course work for option 5.10, created by Veronika Kostromitskaya.\n");
    
    /* Чтение номера команды */
    int command;
    if (scanf("%d", &command) != 1) {
        printf("Error: invalid command\n");
        return 1;
    }
    
    /* Проверка диапазона команды */
    if (command < 0 || command > 8) {
        printf("Error: command must be in range 0-8\n");
        return 1;
    }
    
    /* Обработка команды 5 (справка) - не требует ввода текста */
    if (command == 5) {
        print_help();
        return 0;
    }
    
    /* Пропустить пробелы и табуляции после команды (но не переносы строк) */
    int c;
    while ((c = getchar()) == ' ' || c == '\t') {
        /* Пропускаем пробелы и табуляции */
    }
    if (c != '\n' && c != EOF) {
        ungetc(c, stdin);
    } else if (c == '\n') {
        /* Перенос строки возвращаем обратно, он может быть частью текста */
        ungetc(c, stdin);
    }
    
    /* Чтение текста */
    struct Text text;
    if (read_text(&text) != 0) {
        printf("Error: failed to read text\n");
        return 1;
    }
    
    if (text.count == 0) {
        printf("Error: empty text\n");
        free_text(&text);
        return 1;
    }
    
    /* Выполнение первичной обработки (удаление дубликатов) */
    remove_duplicate_sentences(&text);
    
    /* Выполнение команды */
    switch (command) {
        case 0:
            print_text(&text);
            break;
            
        case 1:
            check_palindromes(&text);
            break;
            
        case 2:
            replace_special_symbols(&text);
            break;
            
        case 3:
            /* Стабильная сортировка по количеству латинских букв */
            sort_by_latin_count(&text);
            print_text(&text);
            break;
            
        case 4:
            remove_mixed_alphabet_sentences(&text);
            break;

        case 8:
            find_sentence_pairs_with_same_words(&text);
            break;
            
        default:
            printf("Error: unknown command\n");
            free_text(&text);
            return 1;
    }
    
    free_text(&text);
    return 0;
}

