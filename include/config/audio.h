#ifndef AUDIO_CONFIG_H
#define AUDIO_CONFIG_H

#define AUDIO_SAMPLE_RATE       48000
#define AUDIO_BITS_PER_SAMPLE   16
#define AUDIO_CHANNELS          1

#define AUDIO_CHUNK_SIZE        4096
#define AUDIO_RING_BUFFER_SIZE  49152
#define AUDIO_HEADER_SIZE       6

#define AUDIO_DMA_BUF_COUNT     2
#define AUDIO_DMA_BUF_LEN       512

#endif
