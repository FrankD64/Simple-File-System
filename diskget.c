#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define SECTOR_SIZE 512
#define ROOT_DIR_SECTORS 14
#define ROOT_DIR_START_SECTOR 19

int get_16bit(unsigned char *buffer, int offset) {
    return buffer[offset] | (buffer[offset + 1] << 8);
}

int get_32bit(unsigned char *buffer, int offset) {
    return buffer[offset] | (buffer[offset + 1] << 8) | 
           (buffer[offset + 2] << 16) | (buffer[offset + 3] << 24);
}

int get_fat_entry(int cluster, unsigned char *fat_table) {
    int offset = cluster + (cluster / 2);
    unsigned char b1 = fat_table[offset];
    unsigned char b2 = fat_table[offset + 1];
    
    int value;
    if (cluster % 2 == 0) {
        value = ((b2 & 0x0F) << 8) | b1;
    } else {
        value = (b2 << 4) | ((b1 & 0xF0) >> 4);
    }
    return value;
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
        i++;
        j = 8;
        while (input[i] != '\0' && j < 11) {
            fat_name[j++] = toupper(input[i++]);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: ./diskget <disk_image> <filename>\n"); [cite: 224]
        return 1;
    }

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) return 1;

    char search_name[12];
    to_fat_name(argv[2], search_name); 

    unsigned char root[SECTOR_SIZE * ROOT_DIR_SECTORS];
    fseek(fp, ROOT_DIR_START_SECTOR * SECTOR_SIZE, SEEK_SET);
    fread(root, 1, sizeof(root), fp);

    int start_cluster = -1;
    int file_size = 0;

    for (int i = 0; i < sizeof(root); i += 32) {
        if (memcmp(&root[i], search_name, 11) == 0) {
            start_cluster = get_16bit(root, i + 26);
            file_size = get_32bit(root, i + 28);
            break;
        }
    }

    if (start_cluster == -1) {
        printf("File not found.\n"); [cite: 222]
        fclose(fp);
        return 1;
    }

    FILE *out = fopen(argv[2], "wb");
    unsigned char fat_table[SECTOR_SIZE * 9];
    // FAT1 starts at sector 1
    fseek(fp, SECTOR_SIZE, SEEK_SET); 
    fread(fat_table, 1, sizeof(fat_table), fp);

    int current_cluster = start_cluster;
    int remaining_bytes = file_size;
    unsigned char block[SECTOR_SIZE];

    while (current_cluster >= 0x002 && current_cluster <= 0xFEF && remaining_bytes > 0) {
        int sector = cluster_to_sector(current_cluster);
        fseek(fp, sector * SECTOR_SIZE, SEEK_SET);
        fread(block, 1, SECTOR_SIZE, fp);
        
        int bytes_to_write = (remaining_bytes > SECTOR_SIZE) ? SECTOR_SIZE : remaining_bytes;
        fwrite(block, 1, bytes_to_write, out);
        
        remaining_bytes -= bytes_to_write;
        current_cluster = get_fat_entry(current_cluster, fat_table);
    }

    fclose(out);
    fclose(fp);
    return 0;
}