#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int cluster_to_sector(int cluster) {
    return 31 + cluster; 
}

void print_date_time(unsigned char *buffer, int offset) {
    int time = get_16bit(buffer, offset);
    int date = get_16bit(buffer, offset + 2);
    
    int year = ((date & 0xFE00) >> 9) + 1980;
    int month = (date & 0x01E0) >> 5;
    int day = date & 0x001F;
    
    int hour = (time & 0xF800) >> 11;
    int minute = (time & 0x07E0) >> 5;
    
    printf("%04d-%02d-%02d %02d:%02d\n", year, month, day, hour, minute); [cite: 210]
}

void list_directory(FILE *fp, int start_sector, const char *path) {
    unsigned char buffer[SECTOR_SIZE];
    fseek(fp, start_sector * SECTOR_SIZE, SEEK_SET);
    fread(buffer, 1, SECTOR_SIZE, fp);
    
    printf("%s\n==================\n", path); [cite: 192]
    
    for (int i = 0; i < SECTOR_SIZE; i += 32) {
        if (buffer[i] == 0x00) break; 
        if (buffer[i] == 0xE5) continue; 
        
        unsigned char attr = buffer[i + 11];
        if (attr == 0x0F || attr == 0x08) continue; 
        
        int first_cluster = get_16bit(buffer, i + 26);
        if (first_cluster == 0 || first_cluster == 1) continue; [cite: 212]
        
        char filename[21] = "";
        char ext[4] = "";
        memcpy(filename, &buffer[i], 8);
        memcpy(ext, &buffer[i + 8], 3);
        
        char full_name[20] = "";
        int j = 0;
        for (int k = 0; k < 8 && filename[k] != ' '; k++) full_name[j++] = filename[k];
        if (ext[0] != ' ') {
            full_name[j++] = '.';
            for (int k = 0; k < 3 && ext[k] != ' '; k++) full_name[j++] = ext[k];
        }
        
        int file_size = get_32bit(buffer, i + 28);
        char type = (attr & 0x10) ? 'D' : 'F'; [cite: 197, 199]
        
        if (buffer[i] != '.') {
            printf("%c %10d %20s ", type, file_size, full_name); 
            print_date_time(buffer, i + 22);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: ./disklist <disk_image>\n"); [cite: 190]
        return 1;
    }

    FILE *fp = fopen(argv[1], "rb");
    if (!fp) return 1;

    // List the root directory
    list_directory(fp, ROOT_DIR_START_SECTOR, "Root");

    fclose(fp);
    return 0;
}