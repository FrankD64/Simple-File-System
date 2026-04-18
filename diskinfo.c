#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SECTOR_SIZE 512
#define ROOT_DIR_SECTORS 14
#define ROOT_DIR_START_SECTOR 19
#define DATA_START_SECTOR 33

int get_16bit(unsigned char *buffer, int offset) {
    return buffer[offset] | (buffer[offset + 1] << 8);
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

int get_file_count(FILE *fp, int start_sector, unsigned char *fat_table) {
    int count = 0;
    unsigned char buffer[SECTOR_SIZE];
    
    fseek(fp, start_sector * SECTOR_SIZE, SEEK_SET);
    fread(buffer, 1, SECTOR_SIZE, fp);
    
    for (int i = 0; i < SECTOR_SIZE; i += 32) {
        if (buffer[i] == 0x00) break; 
        if (buffer[i] == 0xE5) continue; 
        
        unsigned char attr = buffer[i + 11];
         // Skip long file names
        if (attr == 0x0F) continue;
        
        int first_cluster = get_16bit(buffer, i + 26);
        // Skip entries with cluster 0 or 1
        if (first_cluster == 0 || first_cluster == 1) continue; 
        
        if (attr & 0x10) {
            if (buffer[i] != '.') {
                int dir_sector = cluster_to_sector(first_cluster);
                count += get_file_count(fp, dir_sector, fat_table);
            }
        } else if ((attr & 0x08) == 0) {
            count++;
        }
    }
    return count;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: ./diskinfo <disk_image>\n");
        return 1;
    }

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) {
        printf("Error opening file.\n");
        return 1;
    }

    unsigned char boot[SECTOR_SIZE];
    fread(boot, 1, SECTOR_SIZE, fp);

    int bytes_per_sector = get_16bit(boot, 11);
    int total_sectors = get_16bit(boot, 19);
    int num_fats = boot[16];
    int sectors_per_fat = get_16bit(boot, 22);

    // OS Name is stored at byte 3, length 8
    char os_name[9];
    memcpy(os_name, &boot[3], 8);
    os_name[8] = '\0';

    // The disk label is usually found in the root directory
    char disk_label[12] = "";
    unsigned char root[SECTOR_SIZE * ROOT_DIR_SECTORS];
    fseek(fp, ROOT_DIR_START_SECTOR * SECTOR_SIZE, SEEK_SET);
    fread(root, 1, sizeof(root), fp);

    for (int i = 0; i < sizeof(root); i += 32) {
        if (root[i] == 0x00) break;
        if (root[i+11] == 0x08) {
            memcpy(disk_label, &root[i], 11);
            disk_label[11] = '\0';
            break;
        }
    }

    // Read FAT table to calculate free space
    unsigned char fat_table[SECTOR_SIZE * sectors_per_fat];
    fseek(fp, SECTOR_SIZE, SEEK_SET);
    fread(fat_table, 1, sizeof(fat_table), fp);

    int free_sectors = 0;
    int data_sectors = total_sectors - DATA_START_SECTOR + 2; 
    for (int i = 2; i <= data_sectors; i++) {
        if (get_fat_entry(i, fat_table) == 0x000) {
            free_sectors++;
        }
    }

    int total_files = 0;
    for (int s = 0; s < ROOT_DIR_SECTORS; s++) {
        total_files += get_file_count(fp, ROOT_DIR_START_SECTOR + s, fat_table);
    }

    printf("OS Name: %s\n", os_name); [cite: 160]
    printf("Label of the disk: %s\n", disk_label); [cite: 161]
    printf("Total size of the disk: %d\n", total_sectors * bytes_per_sector); [cite: 162, 175]
    printf("Free size of the disk: %d\n", free_sectors * bytes_per_sector); [cite: 163, 176]
    printf("\n==============\n");
    printf("The number of files in the disk: %d\n", total_files); [cite: 170]
    printf("\n==============\n");
    printf("Number of FAT copies: %d\n", num_fats); [cite: 171]
    printf("Sectors per FAT: %d\n", sectors_per_fat); [cite: 172]

    fclose(fp);
    return 0;
}