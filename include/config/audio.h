#ifndef AUDIO_CONFIG_H
#define AUDIO_CONFIG_H

#define AUDIO_SAMPLE_RATE       48000
#define AUDIO_BITS_PER_SAMPLE   16
#define AUDIO_CHANNELS          1

#define AUDIO_CHUNK_SIZE        2048
#define AUDIO_RING_BUFFER_SIZE  16384
#define AUDIO_HEADER_SIZE       6

#define AUDIO_DMA_BUF_COUNT     8
#define AUDIO_DMA_BUF_LEN       1024

#endif
