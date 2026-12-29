/*
 * Headless replay: runs one cartridge with fixed scripted input and prints picture and sound
 * fingerprints. Two builds that behave the same print the same lines.
 *
 * replay <core.so> <bios-dir> <rom> <frames> [bankswitch]
 */
#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "intelliemu_env.h"

#define CHECKPOINT_FRAMES 300u
#define STATE_CHECK_FRAMES 7u
#define INPUT_HOLD_FRAMES 20u
#define FNV_SEED 14695981039346656037u
#define FNV_PRIME 1099511628211u

static const char *bios_dir;
static bool bankswitch;

static uint64_t video_hash = FNV_SEED;
static uint64_t audio_hash = FNV_SEED;
static uint64_t last_picture;
static unsigned picture_changes;

static unsigned pad_bits[2];

static uint64_t hash_bytes(uint64_t hash, const void *data, size_t size)
{
   const unsigned char *p = data;

   while (size--)
      hash = (hash ^ *p++) * FNV_PRIME;
   return hash;
}

static bool environment_cb(unsigned cmd, void *data)
{
   switch (cmd)
   {
      case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
         return true;
      case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
         *(const char **)data = bios_dir;
         return true;
      case RETRO_ENVIRONMENT_GET_VARIABLE:
      {
         struct retro_variable *var = data;

         if (!bankswitch || strcmp(var->key, INTELLIEMU_VAR_BANKSWITCH) != 0)
            return false;
         var->value = "enabled";
         return true;
      }
      default:
         return false;
   }
}

static void video_cb(const void *data, unsigned width, unsigned height, size_t pitch)
{
   uint64_t picture = FNV_SEED;

   for (unsigned y = 0; y < height; y++)
      picture = hash_bytes(picture, (const char *)data + y * pitch, width * sizeof(uint32_t));

   if (picture != last_picture)
      picture_changes++;
   last_picture = picture;
   video_hash = hash_bytes(video_hash, &picture, sizeof(picture));
}

static void audio_cb(int16_t left, int16_t right)
{
   int16_t sample[2] = { left, right };

   audio_hash = hash_bytes(audio_hash, sample, sizeof(sample));
}

static size_t audio_batch_cb(const int16_t *data, size_t frames)
{
   audio_hash = hash_bytes(audio_hash, data, frames * 2 * sizeof(*data));
   return frames;
}

static void input_poll_cb(void)
{
}

static int16_t input_state_cb(unsigned port, unsigned device, unsigned index, unsigned id)
{
   (void)index;
   if (port > 1 || device != RETRO_DEVICE_JOYPAD || id > RETRO_DEVICE_ID_JOYPAD_R3)
      return 0;
   return (pad_bits[port] >> id) & 1u;
}

static uint32_t next_random(uint32_t *state)
{
   *state ^= *state << 13;
   *state ^= *state >> 17;
   *state ^= *state << 5;
   return *state;
}

/* Picks what each controller holds next: nothing, a disc direction, an action button or a keypad key. */
static void script_input(uint32_t *state, void (*keypad_mask)(unsigned, uint32_t))
{
   static const unsigned buttons[] = {
      RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN,
      RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT,
      RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_Y,
   };
   const unsigned button_count = sizeof(buttons) / sizeof(buttons[0]);

   for (unsigned port = 0; port < 2; port++)
   {
      uint32_t roll = next_random(state);
      uint32_t keys = 0;

      pad_bits[port] = 0;
      switch (roll % 4)
      {
         case 1:
            pad_bits[port] = 1u << buttons[(roll >> 8) % button_count];
            break;
         case 2:
            /* A direction together with an action button */
            pad_bits[port] = (1u << buttons[(roll >> 8) % 4]) | (1u << buttons[4 + (roll >> 16) % 3]);
            break;
         case 3:
            keys = 1u << ((roll >> 8) % 12);
            break;
         default:
            break;
      }
      keypad_mask(port, keys);
   }
}

#define LOAD(var, name) \
   do { \
      *(void **)&var = dlsym(core, name); \
      if (!var) { fprintf(stderr, "missing symbol %s\n", name); return 2; } \
   } while (0)

int main(int argc, char **argv)
{
   void (*set_environment)(retro_environment_t);
   void (*set_video_refresh)(retro_video_refresh_t);
   void (*set_audio_sample)(retro_audio_sample_t);
   void (*set_audio_sample_batch)(retro_audio_sample_batch_t);
   void (*set_input_poll)(retro_input_poll_t);
   void (*set_input_state)(retro_input_state_t);
   void (*init)(void);
   void (*deinit)(void);
   bool (*load_game)(const struct retro_game_info *);
   void (*unload_game)(void);
   void (*run)(void);
   void (*keypad_mask)(unsigned, uint32_t);
   size_t (*state_size_of)(void);
   bool (*serialize)(void *, size_t);
   bool (*unserialize)(const void *, size_t);
   void *state = NULL;
   size_t state_size = 0;
   int result = 0;
   struct retro_game_info game = { 0 };
   uint32_t random_state = 0x2463534u;
   unsigned frames;
   void *core;

   if (argc < 5)
   {
      fprintf(stderr, "usage: %s <core.so> <bios-dir> <rom> <frames> [bankswitch]\n", argv[0]);
      return 2;
   }
   bios_dir = argv[2];
   game.path = argv[3];
   frames = (unsigned)strtoul(argv[4], NULL, 10);
   bankswitch = argc > 5;

   /* The core carries on without a BIOS, which would make every fingerprint meaningless. */
   static const char *const bios_names[] = { "exec.bin", "grom.bin", "ecs.bin" };
   for (size_t i = 0; i < sizeof(bios_names) / sizeof(bios_names[0]); i++)
   {
      char path[4096];
      FILE *file;

      snprintf(path, sizeof(path), "%s/%s", bios_dir, bios_names[i]);
      file = fopen(path, "rb");
      if (!file)
      {
         fprintf(stderr, "missing BIOS file %s\n", path);
         return 2;
      }
      fclose(file);
   }

   core = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
   if (!core)
   {
      fprintf(stderr, "%s\n", dlerror());
      return 2;
   }
   LOAD(set_environment, "retro_set_environment");
   LOAD(set_video_refresh, "retro_set_video_refresh");
   LOAD(set_audio_sample, "retro_set_audio_sample");
   LOAD(set_audio_sample_batch, "retro_set_audio_sample_batch");
   LOAD(set_input_poll, "retro_set_input_poll");
   LOAD(set_input_state, "retro_set_input_state");
   LOAD(init, "retro_init");
   LOAD(deinit, "retro_deinit");
   LOAD(load_game, "retro_load_game");
   LOAD(unload_game, "retro_unload_game");
   LOAD(run, "retro_run");
   LOAD(keypad_mask, "intelliemu_keypad_mask");
   LOAD(state_size_of, "retro_serialize_size");
   LOAD(serialize, "retro_serialize");
   LOAD(unserialize, "retro_unserialize");

   set_environment(environment_cb);
   set_video_refresh(video_cb);
   set_audio_sample(audio_cb);
   set_audio_sample_batch(audio_batch_cb);
   set_input_poll(input_poll_cb);
   set_input_state(input_state_cb);
   init();

   if (!load_game(&game))
   {
      puts("load failed");
      deinit();
      dlclose(core);
      return 1;
   }

   /* REPLAY_STATE=1 also saves and reloads the state every few frames; a genuine state must always load. */
   if (getenv("REPLAY_STATE"))
   {
      state_size = state_size_of();
      state = malloc(state_size);
      if (!state)
         return 2;
   }

   for (unsigned frame = 1; frame <= frames; frame++)
   {
      if (frame % INPUT_HOLD_FRAMES == 0)
         script_input(&random_state, keypad_mask);
      run();
      if (state && frame % STATE_CHECK_FRAMES == 0
          && !(serialize(state, state_size) && unserialize(state, state_size)))
      {
         fprintf(stderr, "frame %u: saved state was rejected\n", frame);
         result = 3;
         break;
      }
      if (frame % CHECKPOINT_FRAMES == 0 || frame == frames)
         printf("frame=%u video=%016" PRIx64 " audio=%016" PRIx64 " changes=%u\n",
                frame, video_hash, audio_hash, picture_changes);
   }

   free(state);
   unload_game();
   deinit();
   dlclose(core);
   return result;
}
