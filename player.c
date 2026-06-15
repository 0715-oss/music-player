#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>

#define BUFFER_SIZE 4096
#define MAX_FILENAME 256

typedef struct {
    SDL_AudioDeviceID device;
    SDL_AudioSpec spec;
    uint8_t *audio_buffer;
    uint32_t audio_length;
    uint32_t audio_position;
    int is_playing;
    int volume;  // 0-128
} AudioPlayer;

// 音频回调函数
void audio_callback(void *userdata, uint8_t *stream, int len)
{
    AudioPlayer *player = (AudioPlayer *)userdata;
    
    if (!player->is_playing || player->audio_position >= player->audio_length) {
        SDL_zero(*stream);
        return;
    }
    
    int remaining = player->audio_length - player->audio_position;
    int to_copy = len > remaining ? remaining : len;
    
    // 复制音频数据并应用音量
    for (int i = 0; i < to_copy; i++) {
        int sample = player->audio_buffer[player->audio_position + i];
        sample = (sample * player->volume) / 128;
        stream[i] = sample;
    }
    
    // 填充剩余部分为静音
    if (to_copy < len) {
        SDL_zero(stream[to_copy]);
    }
    
    player->audio_position += to_copy;
}

// 初始化音频播放器
AudioPlayer* player_init()
{
    AudioPlayer *player = (AudioPlayer *)malloc(sizeof(AudioPlayer));
    memset(player, 0, sizeof(AudioPlayer));
    player->volume = 128;  // 默认最大音量
    
    if (SDL_Init(SDL_INIT_AUDIO) < 0) {
        fprintf(stderr, "SDL 初始化失败: %s\n", SDL_GetError());
        free(player);
        return NULL;
    }
    
    return player;
}

// 加载WAV文件
int player_load_wav(AudioPlayer *player, const char *filename)
{
    SDL_AudioSpec desired_spec, obtained_spec;
    SDL_zero(desired_spec);
    
    if (SDL_LoadWAV(filename, &desired_spec, &player->audio_buffer, 
                     &player->audio_length) == NULL) {
        fprintf(stderr, "加载WAV文件失败: %s\n", SDL_GetError());
        return -1;
    }
    
    desired_spec.callback = audio_callback;
    desired_spec.userdata = player;
    
    player->device = SDL_OpenAudioDevice(NULL, 0, &desired_spec, &obtained_spec, 0);
    if (player->device == 0) {
        fprintf(stderr, "打开音频设备失败: %s\n", SDL_GetError());
        SDL_FreeWAV(player->audio_buffer);
        return -1;
    }
    
    memcpy(&player->spec, &obtained_spec, sizeof(SDL_AudioSpec));
    player->audio_position = 0;
    
    return 0;
}

// 播放音乐
void player_play(AudioPlayer *player)
{
    if (player->audio_buffer == NULL) {
        fprintf(stderr, "没有加载音频文件\n");
        return;
    }
    
    player->is_playing = 1;
    player->audio_position = 0;
    SDL_PauseAudioDevice(player->device, 0);
    printf("开始播放...\n");
}

// 暂停播放
void player_pause(AudioPlayer *player)
{
    player->is_playing = 0;
    SDL_PauseAudioDevice(player->device, 1);
    printf("暂停播放\n");
}

// 停止播放
void player_stop(AudioPlayer *player)
{
    player->is_playing = 0;
    player->audio_position = 0;
    SDL_PauseAudioDevice(player->device, 1);
    printf("停止播放\n");
}

// 调节音量
void player_set_volume(AudioPlayer *player, int volume)
{
    if (volume < 0) volume = 0;
    if (volume > 128) volume = 128;
    
    player->volume = volume;
    printf("音量: %d/128 (%d%%)\n", volume, (volume * 100) / 128);
}

// 获取播放进度
float player_get_progress(AudioPlayer *player)
{
    if (player->audio_length == 0) return 0.0f;
    return (float)player->audio_position / player->audio_length;
}

// 清理资源
void player_cleanup(AudioPlayer *player)
{
    if (player == NULL) return;
    
    if (player->device != 0) {
        SDL_CloseAudioDevice(player->device);
    }
    
    if (player->audio_buffer != NULL) {
        SDL_FreeWAV(player->audio_buffer);
    }
    
    free(player);
    SDL_Quit();
}

// 显示帮助信息
void print_help()
{
    printf("\n========== 简易音乐播放器 ==========\n");
    printf("命令列表:\n");
    printf("  p  - 播放\n");
    printf("  space - 暂停\n");
    printf("  s  - 停止\n");
    printf("  +  - 增加音量\n");
    printf("  -  - 减少音量\n");
    printf("  i  - 显示进度信息\n");
    printf("  h  - 显示帮助\n");
    printf("  q  - 退出\n");
    printf("====================================\n\n");
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("用法: %s <audio_file.wav>\n", argv[0]);
        printf("例如: %s music.wav\n", argv[0]);
        return 1;
    }
    
    const char *filename = argv[1];
    
    // 检查文件是否存在
    FILE *f = fopen(filename, "rb");
    if (f == NULL) {
        fprintf(stderr, "错误: 文件 '%s' 不存在\n", filename);
        return 1;
    }
    fclose(f);
    
    // 初始化播放器
    AudioPlayer *player = player_init();
    if (player == NULL) {
        return 1;
    }
    
    // 加载音频文件
    if (player_load_wav(player, filename) < 0) {
        player_cleanup(player);
        return 1;
    }
    
    printf("成功加载: %s\n", filename);
    print_help();
    
    // 主循环
    int running = 1;
    while (running) {
        printf("> ");
        int cmd = getchar();
        getchar();  // 读取换行符
        
        switch (cmd) {
            case 'p':
                player_play(player);
                break;
            case ' ':
                player_pause(player);
                break;
            case 's':
                player_stop(player);
                break;
            case '+':
                player_set_volume(player, player->volume + 10);
                break;
            case '-':
                player_set_volume(player, player->volume - 10);
                break;
            case 'i': {
                float progress = player_get_progress(player);
                printf("播放进度: %.1f%%\n", progress * 100);
                printf("当前位置: %u/%u 字节\n", player->audio_position, player->audio_length);
                break;
            }
            case 'h':
                print_help();
                break;
            case 'q':
                running = 0;
                break;
            default:
                printf("未知命令\n");
        }
    }
    
    player_cleanup(player);
    printf("播放器已关闭\n");
    
    return 0;
}
