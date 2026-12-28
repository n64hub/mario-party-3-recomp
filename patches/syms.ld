/* The natives the patches call: each address is a dummy N64Recomp turns into a call of the C function of that name
   (the runtime's <libultra function>_recomp, or src/game's). patches.h renames the libultra calls. */
__start = 0x80000000;

recomp_load_overlays = 0x8F000000;
osRecvMesg_recomp = 0x8F000004;
osEPiStartDma_recomp = 0x8F000008;
recomp_prc_resume = 0x8F00000C;
recomp_prc_yield = 0x8F000010;
recomp_prc_exit = 0x8F000014;
recomp_prc_reset = 0x8F000018;
recomp_survey_register = 0x8F00001C;
recomp_hud_widest = 0x8F000020;
mp_aspect_ratio = 0x8F000024;
recomp_camera_list_ends = 0x8F000028;
recomp_picture_overscan = 0x8F00002C;
recomp_hud_cursor_at = 0x8F000030;
recomp_bg_zoom_2d = 0x8F000034;
recomp_window_text_clean = 0x8F000038;
mp_hud_share = 0x8F00003C;
recomp_hud_scene_zoom = 0x8F000040;
recomp_hud_scene_centre = 0x8F000044;
mp_netplay_flush = 0x8F000048;
mp3_netplay_noise_mask = 0x8F00004C;
mp3_netplay_facts_age = 0x8F000050;
mp_play_aspect_ratio = 0x8F000054;
mp3_netplay_test_buttons = 0x8F000058;
recomp_hud_picture_sides = 0x8F00005C;
recomp_hud_scene_pieces = 0x8F000060;
recomp_hud_scene_pattern = 0x8F000064;
mp3_online_on = 0x8F000068;
mp3_online_show = 0x8F00006C;
mp3_online_showing = 0x8F000070;
mp3_online_sound = 0x8F000074;
recomp_background_colors = 0x8F000078;
recomp_background_gray = 0x8F00007C;
osDestroyThread_recomp = 0x8F000080;
mp3_party_items_on = 0x8F000084;
