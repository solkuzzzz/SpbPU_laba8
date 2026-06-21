#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <windows.h>
#include <ctype.h>

#define MAX_RECORDS 100
#define MAX_LEN 256
#define HASH_MODULO 10

typedef struct {
    char surname[MAX_LEN];
    char name[MAX_LEN];
    char patronymic[MAX_LEN];
    char full_name[MAX_LEN];
} Record;

typedef struct {
    unsigned int hash_val;
    int original_index;
} HashEntry;

/* ========== Проверка: строка содержит только буквы (кириллица + латиница) и дефис ========== */
int is_valid_name(const char* str) {
    if (str == NULL || str[0] == '\0') return 0;

    for (int i = 0; str[i] != '\0'; i++) {
        unsigned char c = (unsigned char)str[i];

        /* Латинские буквы */
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) continue;

        /* Кириллица в Windows-1251: А-Я = 0xC0-0xDF, а-я = 0xE0-0xFF, Ё = 0xA8, ё = 0xB8 */
        if (c >= 0xC0 && c <= 0xFF) continue;
        if (c == 0xA8 || c == 0xB8) continue;

        /* Дефис допустим (двойные фамилии: Иванов-Петров) */
        if (c == '-') {
            /* Дефис не может быть первым, последним или двойным */
            if (i == 0 || str[i + 1] == '\0' || str[i + 1] == '-') return 0;
            continue;
        }

        /* Всё остальное — недопустимо */
        return 0;
    }
    return 1;
}

/* ========== Очистка буфера ввода ========== */
void clear_input_buffer() {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

/* ========== Безопасный ввод одного слова с валидацией ========== */
int input_name_part(const char* prompt, char* out, unsigned int size) {
    char buf[MAX_LEN];
    while (1) {
        printf("%s", prompt);
        if (scanf_s("%255s", buf, (unsigned)sizeof(buf)) != 1) {
            clear_input_buffer();
            printf("  [!] Ошибка ввода. Попробуйте снова.\n");
            continue;
        }
        clear_input_buffer();

        if (!is_valid_name(buf)) {
            printf("  [!] Недопустимый ввод: \"%s\"\n", buf);
            printf("      Допускаются только буквы и дефис (без цифр и символов).\n");
            continue;
        }

        strcpy_s(out, size, buf);
        return 1;
    }
}

/* ========== Хеш-функция DJB2 ========== */
unsigned int hash_string(const char* str) {
    unsigned int hash = 5381;
    int c;
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash;
}

unsigned int compute_record_hash(const char* s, const char* n, const char* p) {
    unsigned int h = hash_string(s) + hash_string(n) + hash_string(p);
    return h % HASH_MODULO;
}

int compare_hashes(const void* a, const void* b) {
    HashEntry* entryA = (HashEntry*)a;
    HashEntry* entryB = (HashEntry*)b;
    return (entryA->hash_val > entryB->hash_val) - (entryA->hash_val < entryB->hash_val);
}

/* ========== Главная программа ========== */
int main() {
    setlocale(LC_ALL, "Rus");
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    Record db[MAX_RECORDS];
    HashEntry hash_table[MAX_RECORDS];
    int record_count = 0;

    /* 1. Чтение файла */
    FILE* file;
    if (fopen_s(&file, "db.txt", "r") != 0) {
        printf("Ошибка: Создайте файл db.txt в папке с проектом\n");
        system("pause");
        return 1;
    }

    printf("--- ИСХОДНАЯ БАЗА И ХЕШИ ---\n");
    printf("%-4s | %-35s | %-10s\n", "№", "ФИО", "Хеш");
    printf("----------------------------------------------------------\n");

    char line[MAX_LEN];
    while (fgets(line, sizeof(line), file) && record_count < MAX_RECORDS) {
        line[strcspn(line, "\n")] = 0;
        if (strlen(line) < 5) continue;

        char s[MAX_LEN], n[MAX_LEN], p[MAX_LEN];
        if (sscanf_s(line, "%s %s %s",
            s, (unsigned)_countof(s),
            n, (unsigned)_countof(n),
            p, (unsigned)_countof(p)) == 3)
        {
            /* Валидация данных из файла */
            if (!is_valid_name(s) || !is_valid_name(n) || !is_valid_name(p)) {
                printf("[!] Пропущена строка с недопустимыми данными: %s\n", line);
                continue;
            }

            strcpy_s(db[record_count].surname, MAX_LEN, s);
            strcpy_s(db[record_count].name, MAX_LEN, n);
            strcpy_s(db[record_count].patronymic, MAX_LEN, p);
            sprintf_s(db[record_count].full_name, MAX_LEN, "%s %s %s", s, n, p);

            unsigned int h = compute_record_hash(s, n, p);
            hash_table[record_count].hash_val = h;
            hash_table[record_count].original_index = record_count;

            printf("%-4d | %-35s | %-10u\n",
                record_count, db[record_count].full_name, h);
            record_count++;
        }
    }
    fclose(file);

    if (record_count == 0) {
        printf("База данных пуста или содержит только недопустимые записи.\n");
        system("pause");
        return 1;
    }

    /* 2. Сортировка таблицы хешей */
    qsort(hash_table, record_count, sizeof(HashEntry), compare_hashes);

    /* 3. Ввод запроса с валидацией */
    char s_sur[MAX_LEN], s_nam[MAX_LEN], s_pat[MAX_LEN];

    printf("\nВведите ФИО для поиска:\n");
    input_name_part("  Фамилия  : ", s_sur, MAX_LEN);
    input_name_part("  Имя      : ", s_nam, MAX_LEN);
    input_name_part("  Отчество : ", s_pat, MAX_LEN);

    char search_full[MAX_LEN];
    sprintf_s(search_full, MAX_LEN, "%s %s %s", s_sur, s_nam, s_pat);
    unsigned int search_hash = compute_record_hash(s_sur, s_nam, s_pat);

    printf("\nИщем: \"%s\"\n", search_full);
    printf("Искомый хеш: %u\n", search_hash);

    /* 4. ЭТАП 1: Бинарный поиск по хешам */
    int low = 0, high = record_count - 1, found_pos = -1, bin_cmp = 0;
    while (low <= high) {
        bin_cmp++;
        int mid = low + (high - low) / 2;
        if (hash_table[mid].hash_val == search_hash) {
            found_pos = mid;
            break;
        }
        if (hash_table[mid].hash_val < search_hash) low = mid + 1;
        else                                         high = mid - 1;
    }

    if (found_pos == -1) {
        printf("\nХеш не найден. Бинарных сравнений: %d\n", bin_cmp);
        printf("Запись с таким ФИО отсутствует в базе.\n");
        system("pause");
        return 0;
    }

    /* Расширяем диапазон (все записи с таким же хешем) */
    int start = found_pos, end = found_pos;
    while (start > 0 && hash_table[start - 1].hash_val == search_hash) { start--; bin_cmp++; }
    while (end < record_count - 1 && hash_table[end + 1].hash_val == search_hash) { end++; bin_cmp++; }

    printf("Найдено совпадений хеша: %d (Бинарных сравнений: %d)\n",
        end - start + 1, bin_cmp);

    /* 5. ЭТАП 2: Линейная проверка (разрешение коллизий) */
    int seq_cmp = 0, found_final = 0;
    printf("\n--- ПРОВЕРКА КОЛЛИЗИЙ ---\n");
    for (int i = start; i <= end; i++) {
        seq_cmp++;
        int idx = hash_table[i].original_index;
        if (strcmp(db[idx].full_name, search_full) == 0) {
            printf("[OK] Найдено: %s (Индекс %d)\n", db[idx].full_name, idx);
            found_final++;
        }
        else {
            printf("[!] Коллизия: %s (Хеши совпали, данные - нет)\n", db[idx].full_name);
        }
    }

    printf("\n--- ИТОГ ---\n");
    printf("Бинарных сравнений    : %d\n", bin_cmp);
    printf("Последовательных      : %d\n", seq_cmp);
    printf("Всего сравнений       : %d\n", bin_cmp + seq_cmp);
    printf("Результатов найдено   : %d\n", found_final);

    system("pause");
    return 0;
}
