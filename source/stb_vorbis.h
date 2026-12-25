/* stb_vorbis.h - wrapper header for stb_vorbis.c */
#ifndef STB_VORBIS_H
#define STB_VORBIS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct stb_vorbis stb_vorbis;
typedef struct {
    int sample_rate;
    int channels;
    unsigned int setup_memory_required;
    unsigned int setup_temp_memory_required;
    unsigned int temp_memory_required;
    int max_frame_size;
} stb_vorbis_info;

typedef struct {
    char **comment_list;
    int comment_count;
} stb_vorbis_comment;

enum STB_VORBIS_ERROR {
    VORBIS__no_error = 0,
    VORBIS_need_more_data = 1,
    VORBIS_invalid_api_mixing = 2,
    VORBIS_outofmem = 3,
    VORBIS_feature_not_supported = 4,
    VORBIS_too_many_channels = 5,
    VORBIS_file_open_failure = 6,
    VORBIS_seek_without_length = 7,
    VORBIS_unexpected_eof = 8,
    VORBIS_seek_invalid = 9,
};

stb_vorbis *stb_vorbis_open_filename(const char *filename, int *error, void *alloc_buffer);
stb_vorbis *stb_vorbis_open_memory(const unsigned char *data, int len, int *error, void *alloc_buffer);
void stb_vorbis_close(stb_vorbis *f);

int stb_vorbis_get_samples_short_interleaved(stb_vorbis *f, int channels, short *buffer, int num_shorts);
int stb_vorbis_get_samples_float_interleaved(stb_vorbis *f, int channels, float *buffer, int num_floats);
stb_vorbis_info stb_vorbis_get_info(stb_vorbis *f);
int stb_vorbis_get_error(stb_vorbis *f);
unsigned int stb_vorbis_stream_length_in_samples(stb_vorbis *f);
int stb_vorbis_seek_frame(stb_vorbis *f, unsigned int sample_number);
int stb_vorbis_seek_start(stb_vorbis *f);

#ifdef __cplusplus
}
#endif

#endif
