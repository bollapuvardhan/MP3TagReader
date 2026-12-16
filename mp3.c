#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
struct frame_entry {
    char id[5];
    unsigned char flags[2];
    unsigned int size;
    unsigned char *data;
};
unsigned int get_syncsafe_size(const unsigned char bytes[4])
{
    return ((unsigned int)(bytes[0] & 0x7F) << 21) |
           ((unsigned int)(bytes[1] & 0x7F) << 14) |
           ((unsigned int)(bytes[2] & 0x7F) << 7)  |
           (unsigned int)(bytes[3] & 0x7F);
}
unsigned int get_be32_size(const unsigned char bytes[4])
{
    return ((unsigned int)bytes[0] << 24) |
           ((unsigned int)bytes[1] << 16) |
           ((unsigned int)bytes[2] << 8)  |
           (unsigned int)bytes[3];
}
void write_syncsafe_size(unsigned int size, unsigned char out[4])
{
    out[0] = (size >> 21) & 0x7F;
    out[1] = (size >> 14) & 0x7F;
    out[2] = (size >> 7)  & 0x7F;
    out[3] = size & 0x7F;
}
void write_be32_size(unsigned int size, unsigned char out[4])
{
    out[0] = (size >> 24) & 0xFF;
    out[1] = (size >> 16) & 0xFF;
    out[2] = (size >> 8)  & 0xFF;
    out[3] = size & 0xFF;
}
void parse_text_frame(const unsigned char *data, unsigned int frame_size, char *dest, size_t dest_size)
{
    if (frame_size <= 1 || dest_size == 0)
    {
        dest[0] = '\0';
        return;
    }
    unsigned char encoding = data[0];
    size_t out_idx = 0;
    if (encoding == 1 || encoding == 2)
    {
        unsigned int start = (frame_size >= 3) ? 3 : 1;
        for (unsigned int i = start; i < frame_size && out_idx < dest_size - 1; i += 2)
        {
            if (data[i] != '\0')
                dest[out_idx++] = (char)data[i];
        }
        dest[out_idx] = '\0';
    }
    else
    {
        size_t len = frame_size - 1;
        if (len >= dest_size)
            len = dest_size - 1;
        memcpy(dest, &data[1], len);
        dest[len] = '\0';
    }
}
int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "-h") == 0)
    {
        printf("\n----------------MP3 TAG EDITOR----------------\n");
        printf("-h : HELP\n");
        printf("-v <file> : View MP3 tag information\n");
        printf("-e <file> <option> <value> : Edit MP3 tag information\n");
        printf("   -t : Title\n   -a : Artist\n   -A : Album\n   -y : Year\n   -c : Comment\n");
        printf("----------------------------------------------\n");
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "-v") == 0)
    {
        FILE *fp = fopen(argv[2], "rb");
        if (fp == NULL)
        {
            perror("fopen");
            return 1;
        }
        unsigned char v1_buf[128];
        if (fseek(fp, -128, SEEK_END) == 0 && fread(v1_buf, 1, 128, fp) == 128)
        {
            if (strncmp((char *)v1_buf, "TAG", 3) == 0)
            {
                char v1_title[31] = {0}, v1_artist[31] = {0}, v1_album[31] = {0};
                char v1_year[5] = {0}, v1_comment[31] = {0};

                strncpy(v1_title, (char *)v1_buf + 3, 30);
                strncpy(v1_artist, (char *)v1_buf + 33, 30);
                strncpy(v1_album, (char *)v1_buf + 63, 30);
                strncpy(v1_year, (char *)v1_buf + 93, 4);
                strncpy(v1_comment, (char *)v1_buf + 97, 30);
                printf("\n-------------------ID3v1 TAG INFO-------------------\n");
                printf("Title   : %s\n", v1_title);
                printf("Artist  : %s\n", v1_artist);
                printf("Album   : %s\n", v1_album);
                printf("Year    : %s\n", v1_year);
                printf("Comment : %s\n", v1_comment);
                printf("Genre   : %u\n", v1_buf[127]);
                printf("----------------------------------------------------\n");
            }
        }
        rewind(fp);
        unsigned char header[10];
        if (fread(header, 1, 10, fp) != 10 || strncmp((char *)header, "ID3", 3) != 0)
        {
            printf("\nID3v2 header not found in file.\n");
            fclose(fp);
            return 0;
        }
        int major = header[3];
        int revision = header[4];
        unsigned int tag_size = get_syncsafe_size(&header[6]);
        printf("\nID3v2 tag found: ID3v2.%d.%d\n", major, revision);
        printf("Tag Size   : %u bytes\n", tag_size);
        char title[128] = "";
        char artist[128] = "";
        char album[128] = "";
        char year[128] = "";
        char genre[128] = "";
        char comment[128] = "";
        unsigned int bytes_scanned = 0;
        unsigned char fhead[10];
        unsigned char data[4096];
        while (bytes_scanned + 10 <= tag_size)
        {
            if (fread(fhead, 1, 10, fp) != 10)
                break;
            bytes_scanned += 10;

            if (fhead[0] == '\0')
                break;

            char id[5];
            memcpy(id, fhead, 4);
            id[4] = '\0';

            unsigned int fsize = (major == 4) ? get_syncsafe_size(&fhead[4]) : get_be32_size(&fhead[4]);
            if (fsize > (tag_size - bytes_scanned))
                fsize = tag_size - bytes_scanned;

            if (fsize > sizeof(data))
            {
                fseek(fp, fsize, SEEK_CUR);
                bytes_scanned += fsize;
                continue;
            }
            if (fread(data, 1, fsize, fp) != fsize)
                break;
            bytes_scanned += fsize;
            if (strcmp(id, "TIT2") == 0)
                parse_text_frame(data, fsize, title, sizeof(title));
            else if (strcmp(id, "TPE1") == 0)
                parse_text_frame(data, fsize, artist, sizeof(artist));
            else if (strcmp(id, "TALB") == 0)
                parse_text_frame(data, fsize, album, sizeof(album));
            else if (strcmp(id, "TYER") == 0 || strcmp(id, "TDRC") == 0)
                parse_text_frame(data, fsize, year, sizeof(year));
            else if (strcmp(id, "TCON") == 0)
                parse_text_frame(data, fsize, genre, sizeof(genre));
            else if (strcmp(id, "COMM") == 0 && fsize > 4)
            {
                unsigned int pos = 4;
                while (pos < fsize && data[pos] != 0)
                    pos++;
                if (pos < fsize)
                {
                    pos++;
                    unsigned int len = fsize - pos;
                    if (len >= sizeof(comment))
                        len = sizeof(comment) - 1;
                    memcpy(comment, &data[pos], len);
                    comment[len] = '\0';
                }
            }
        }

        printf("\n-------------------ID3v2 METADATA-------------------\n");
        printf("Title   : %s\n", title[0] ? title : "Not Available");
        printf("Artist  : %s\n", artist[0] ? artist : "Not Available");
        printf("Album   : %s\n", album[0] ? album : "Not Available");
        printf("Year    : %s\n", year[0] ? year : "Not Available");
        printf("Genre   : %s\n", genre[0] ? genre : "Not Available");
        printf("Comment : %s\n", comment[0] ? comment : "Not Available");
        printf("----------------------------------------------------\n");
        fclose(fp);
        return 0;
    }
    if (argc == 5 && strcmp(argv[1], "-e") == 0)
    {
        char target_id[5];
        if (strcmp(argv[3], "-t") == 0)
            strcpy(target_id, "TIT2");
        else if (strcmp(argv[3], "-a") == 0)
            strcpy(target_id, "TPE1");
        else if (strcmp(argv[3], "-A") == 0)
            strcpy(target_id, "TALB");
        else if (strcmp(argv[3], "-y") == 0)
            strcpy(target_id, "TYER");
        else if (strcmp(argv[3], "-c") == 0)
            strcpy(target_id, "COMM");
        else
        {
            printf("Invalid edit option: %s\n", argv[3]);
            return 1;
        }
        char input_file[256];
        if (access("temp.mp3", F_OK) == 0)
            strcpy(input_file, "temp.mp3");
        else
            strcpy(input_file, argv[2]);

        FILE *src = fopen(input_file, "rb");
        if (src == NULL)
        {
            perror("fopen");
            return 1;
        }
        unsigned char header[10];
        int has_id3 = 0;
        unsigned int orig_tag_size = 0;
        int orig_version = 3;
        if (fread(header, 1, 10, src) == 10 && strncmp((char *)header, "ID3", 3) == 0)
        {
            has_id3 = 1;
            orig_version = header[3];
            orig_tag_size = get_syncsafe_size(&header[6]);
        }
        struct frame_entry frames[64];
        int frame_count = 0;
        int frame_matched = 0;
        if (has_id3)
        {
            unsigned int bytes_scanned = 0;
            while (bytes_scanned + 10 <= orig_tag_size && frame_count < 64)
            {
                unsigned char fhead[10];
                if (fread(fhead, 1, 10, src) != 10)
                    break;
                bytes_scanned += 10;

                if (fhead[0] == '\0')
                    break;

                char cur_id[5];
                memcpy(cur_id, fhead, 4);
                cur_id[4] = '\0';
                unsigned int cur_size = (orig_version == 4) ? get_syncsafe_size(&fhead[4]) : get_be32_size(&fhead[4]);
                if (cur_size > (orig_tag_size - bytes_scanned))
                    break;

                unsigned char *cur_data = malloc(cur_size);
                if (fread(cur_data, 1, cur_size, src) != cur_size)
                {
                    free(cur_data);
                    break;
                }
                bytes_scanned += cur_size;
                int match = (strcmp(cur_id, target_id) == 0);
                if (!match && strcmp(target_id, "TYER") == 0 && strcmp(cur_id, "TDRC") == 0)
                    match = 1;

                if (match)
                {
                    frame_matched = 1;
                    free(cur_data);
                    size_t val_len = strlen(argv[4]);
                    strcpy(frames[frame_count].id, target_id);
                    frames[frame_count].flags[0] = 0;
                    frames[frame_count].flags[1] = 0;
                    if (strcmp(target_id, "COMM") == 0)
                    {
                        frames[frame_count].size = 5 + (unsigned int)val_len;
                        frames[frame_count].data = malloc(frames[frame_count].size);
                        frames[frame_count].data[0] = 0;
                        memcpy(&frames[frame_count].data[1], "eng", 3);
                        frames[frame_count].data[4] = 0;
                        memcpy(&frames[frame_count].data[5], argv[4], val_len);
                    }
                    else
                    {
                        frames[frame_count].size = 1 + (unsigned int)val_len;
                        frames[frame_count].data = malloc(frames[frame_count].size);
                        frames[frame_count].data[0] = 0;
                        memcpy(&frames[frame_count].data[1], argv[4], val_len);
                    }
                }
                else
                {
                    strcpy(frames[frame_count].id, cur_id);
                    frames[frame_count].flags[0] = fhead[8];
                    frames[frame_count].flags[1] = fhead[9];
                    frames[frame_count].size = cur_size;
                    frames[frame_count].data = cur_data;
                }
                frame_count++;
            }
        }

        if (!frame_matched && frame_count < 64)
        {
            size_t val_len = strlen(argv[4]);
            strcpy(frames[frame_count].id, target_id);
            frames[frame_count].flags[0] = 0;
            frames[frame_count].flags[1] = 0;
            if (strcmp(target_id, "COMM") == 0)
            {
                frames[frame_count].size = 5 + (unsigned int)val_len;
                frames[frame_count].data = malloc(frames[frame_count].size);
                frames[frame_count].data[0] = 0;
                memcpy(&frames[frame_count].data[1], "eng", 3);
                frames[frame_count].data[4] = 0;
                memcpy(&frames[frame_count].data[5], argv[4], val_len);
            }
            else
            {
                frames[frame_count].size = 1 + (unsigned int)val_len;
                frames[frame_count].data = malloc(frames[frame_count].size);
                frames[frame_count].data[0] = 0;
                memcpy(&frames[frame_count].data[1], argv[4], val_len);
            }
            frame_count++;
        }

        unsigned int new_tag_size = 0;
        for (int i = 0; i < frame_count; i++)
            new_tag_size += 10 + frames[i].size;
        new_tag_size += 128;
        FILE *dest = fopen("temp_new.mp3", "wb");
        if (dest == NULL)
        {
            perror("fopen temp_new.mp3");
            fclose(src);
            return 1;
        }
        unsigned char out_hdr[10] = {'I', 'D', '3', 3, 0, 0, 0, 0, 0, 0};
        write_syncsafe_size(new_tag_size, &out_hdr[6]);
        fwrite(out_hdr, 1, 10, dest);
        for (int i = 0; i < frame_count; i++)
        {
            unsigned char fsize_bytes[4];
            write_be32_size(frames[i].size, fsize_bytes);
            fwrite(frames[i].id, 1, 4, dest);
            fwrite(fsize_bytes, 1, 4, dest);
            fwrite(frames[i].flags, 1, 2, dest);
            fwrite(frames[i].data, 1, frames[i].size, dest);
            free(frames[i].data);
        }
        for (int i = 0; i < 128; i++)
            fputc(0, dest);

        if (has_id3)
            fseek(src, 10 + orig_tag_size, SEEK_SET);
        else
            fseek(src, 0, SEEK_SET);

        unsigned char copy_buf[8192];
        size_t n;
        while ((n = fread(copy_buf, 1, sizeof(copy_buf), src)) > 0)
        {
            fwrite(copy_buf, 1, n, dest);
        }
        fclose(src);
        fclose(dest);
        remove("temp.mp3");
        if (rename("temp_new.mp3", "temp.mp3") != 0)
        {
            perror("rename");
            return 1;
        }
        printf("\nTag updated successfully!\nOutput file: temp.mp3\n");
        return 0;
    }
    printf("Usage:\n");
    printf("./a.out -h\n");
    printf("./a.out -v <mp3_file>\n");
    printf("./a.out -e <mp3_file> <option> <value>\n");
    return 1;
}