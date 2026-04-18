#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>

#define SECTOR_SIZE 512
#define ROOT_DIR_SECTORS 14
#define ROOT_DIR_START_SECTOR 19

int get_16bit(unsigned char *buffer, int offset) {
    return buffer[offset] | (buffer[offset + 1] << 8);
}

int get_fat_entry(int cluster, unsigned char *fat_table) {
    int offset = cluster + (cluster / 2);
    unsigned char b1 = fat_table[offset];
    unsigned char b2 = fat_table[offset + 1];
    
    if (cluster % 2 == 0) return ((b2 & 0x0F) << 8) | b1;
    else return (b2 << 4) | ((b1 & 0xF0) >> 4);
}

void set_fat_entry(int cluster, int value, unsigned char *fat_table) {
    int offset = cluster + (cluster / 2);
    unsigned char b1 = fat_table[offset];
    unsigned char b2 = fat_table[offset + 1];

    if (cluster % 2 == 0) {
        fat_table[offset] = value & 0xFF;
        fat_table[offset + 1] = (b2 & 0xF0) | ((value >> 8) & 0x0F);
    } else {
        fat_table[offset] = (b1 & 0x0F) | ((value & 0x0F) << 4);
        fat_table[offset + 1] = (value >> 4) & 0xFF;
    }
}

int cluster_to_sector(int cluster) {
    return 31 + cluster;
}

void to_fat_name(char *input, char *fat_name) {
    memset(fat_name, ' ', 11);
    int i = 0, j = 0;
    while (input[i] != '.' && input[i] != '\0' && j < 8) {
        fat_name[j++] = toupper(input[i++]);
    }
    if (input[i] == '.') {
        i++; j = 8;
        while (input[i] != '\0' && j < 11) {
            fat_name[j++] = toupper(input[i++]);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: ./diskput <disk_image> <filename>\n"); [cite: 253]
        return 1;
    }

    FILE *in = fopen(argv[2], "rb");
    if (!in) {
        printf("File not found.\n"); [cite: 245]
        return 1;
    }

    FILE *fp = fopen(argv[1], "rb+");
    if (!fp) return 1;

    struct stat st;
    stat(argv[2], &st);
    int file_size = st.st_size;

    unsigned char fat_table[SECTOR_SIZE * 9];
    fseek(fp, SECTOR_SIZE, SEEK_SET);
    fread(fat_table, 1, sizeof(fat_table), fp);

    // Count free clusters
    int free_clusters = 0;
    // 2848 total clusters max
    for (int i = 2; i <= 2848; i++) { 
        if (get_fat_entry(i, fat_table) == 0x000) free_clusters++;
    }

    int clusters_needed = (file_size + SECTOR_SIZE - 1) / SECTOR_SIZE;
    if (free_clusters < clusters_needed) {
        printf("No enough free space in the disk image.\n"); [cite: 247]
        fclose(fp); fclose(in);
        return 1;
    }

    char search_name[12];
    to_fat_name(argv[2], search_name);

    unsigned char root[SECTOR_SIZE * ROOT_DIR_SECTORS];
    fseek(fp, ROOT_DIR_START_SECTOR * SECTOR_SIZE, SEEK_SET);
    fread(root, 1, sizeof(root), fp);

    int free_dir_index = -1;
    for (int i = 0; i < sizeof(root); i += 32) {
        if (root[i] == 0x00 || root[i] == 0xE5) {
            free_dir_index = i;
            break;
        }
        if (memcmp(&root[i], search_name, 11) == 0) {
            printf("There is a file of the same name in the disk\n"); [cite: 370]
            return 1;
        }
    }

    if (free_dir_index == -1) return 1; 

    // Find free clusters and write file data
    int prev_cluster = -1;
    int first_cluster = -1;
    unsigned char block[SECTOR_SIZE];
    int bytes_read;

    for (int i = 2; i <= 2848 && file_size > 0; i++) {
        if (get_fat_entry(i, fat_table) == 0x000) {
            if (first_cluster == -1) first_cluster = i;
            if (prev_cluster != -1) set_fat_entry(prev_cluster, i, fat_table);
            
            set_fat_entry(i, 0xFFF, fat_table); 
            
            memset(block, 0, SECTOR_SIZE);
            bytes_read = fread(block, 1, SECTOR_SIZE, in);
            
            fseek(fp, cluster_to_sector(i) * SECTOR_SIZE, SEEK_SET);
            fwrite(block, 1, SECTOR_SIZE, fp);
            
            file_size -= bytes_read;
            prev_cluster = i;
        }
    }

    // Write back both FAT tables
    fseek(fp, SECTOR_SIZE, SEEK_SET);
    fwrite(fat_table, 1, sizeof(fat_table), fp);
    fseek(fp, SECTOR_SIZE * 10, SEEK_SET);
    fwrite(fat_table, 1, sizeof(fat_table), fp);

    // Update root directory entry
    memset(&root[free_dir_index], 0, 32);
    memcpy(&root[free_dir_index], search_name, 11);
    // File attribute
    root[free_dir_index + 11] = 0x00; 
    
    // Set first cluster
    root[free_dir_index + 26] = first_cluster & 0xFF;
    root[free_dir_index + 27] = (first_cluster >> 8) & 0xFF;
    
    // Set file size
    int orig_size = st.st_size;
    root[free_dir_index + 28] = orig_size & 0xFF;
    root[free_dir_index + 29] = (orig_size >> 8) & 0xFF;
    root[free_dir_index + 30] = (orig_size >> 16) & 0xFF;
    root[free_dir_index + 31] = (orig_size >> 24) & 0xFF;

    fseek(fp, ROOT_DIR_START_SECTOR * SECTOR_SIZE, SEEK_SET);
    fwrite(root, 1, sizeof(root), fp);

    fclose(in);
    fclose(fp);
    return 0;
}