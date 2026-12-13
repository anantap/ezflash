#include <gba_video.h>
#include <gba_interrupt.h>
#include <gba_systemcalls.h>
#include <gba_input.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_dma.h>
#include <string.h>
#include <stdarg.h>
#include <gba_timers.h>

#include "ff.h"
#include "draw.h"
#include "ui/ui.h"
#include "ezkernel.h"
#include "Ezcard_OP.h"
#include "saveMODE.h"
#include "RTC.h"
#include "NORflash_OP.h"
#include "lang.h"
#include "GBApatch.h"
#include "showcht.h"

#include "images/splash.h"
#include "images/SD.h"
#include "images/NOR.h" 
#include "images/SET.h"
#include "images/HELP.h"
#include "images/RECENTLY.h"

#include "images/MENU.h"
#include "images/icons.h"
#include "images/nor_icon.h"
#include "images/icon_FC.h"
#include "images/icon_GB.h"
#include "images/NOTFOUND.h"

#include "images/Chinese_manual.h"
#include "images/English_manual.h"

#include "jagoombacolor.h"
#include "pocketnes.h"



FM_FILE_FS pFilename_buffer[MAX_files]EWRAM_BSS;
FM_NOR_FS pNorFS[MAX_NOR]EWRAM_BSS;
FM_Folder_FS pFolder[MAX_folder]EWRAM_BSS;

FM_FILE_FS pFilename_temp;

u32 FAT_table_buffer[FAT_table_size/4]EWRAM_BSS;
u8 pReadCache [MAX_pReadCache_size]EWRAM_BSS;

u8 p_recently_play[10][512]EWRAM_BSS;
TCHAR currentpath_temp[MAX_path_len];
TCHAR current_filename[200];

u8 p_folder_select_show_offset[100]EWRAM_BSS;
u8 p_folder_select_file_select[100]EWRAM_BSS;
u32 folder_select;

u32 game_total_SD;
u32 game_total_NOR;
u32 folder_total;

u32 gl_currentpage;
u32 gl_norOffset;
u16 gl_select_lang;
u16 gl_engine_sel;

u16 gl_show_Thumbnail;
u16 gl_ingame_RTC_open_status;


u8 __attribute__((aligned(4)))GAMECODE[4];

FATFS EZcardFs;
FILINFO fileinfo;
DIR dir;
FIL gfile;
u8 dwName;

u16 gl_reset_on;
u16 gl_rts_on;
u16 gl_sleep_on;
u16 gl_cheat_on;

//----------------------------------------
u16 gl_color_selected 		= RGB(31,31,31);
u16 gl_color_text 				= RGB(18,18,18);
u16 gl_color_selectBG_sd 	= RGB(31,31,31);
u16 gl_color_selectBG_nor = RGB(31,31,31);
u16 gl_color_MENU_btn			= RGB(6,6,6);
u16 gl_color_cheat_count  = RGB(31,31,31);
u16 gl_color_cheat_black  = RGB(00,00,00);
u16 gl_color_NORFULL      = RGB(31,13,12);
u16 gl_color_btn_clean    = RGB(6,6,6);
//******************************************************************************
void delay(u32 R0)
{
  int volatile i;

  for ( i = R0; i; --i );
  return;
}
//---------------------------------------------------------------------------------
void wait_btn()
{
	while(1)
	{
		scanKeys();
		u16 keys = keysUp();
		if (keys & KEY_B) {
			break;
		}
	}
	//while(*(vu16*)0x04000130 == 0x3FF );
	//while(*(vu16*)0x04000130 != 0x3FF );
}
//---------------------------------------------------------------------------------
void Show_help_window()
{
	static const char *const keys[] = { "START", "L + A", "L + START" };
	const char *what[3];
	what[0] = gl_START_help; what[1] = gl_L_A_help; what[2] = gl_LSTART_help;
	ui_bg(0, 0, UI_W, UI_H);
	for (int i = 0; i < 3; i++) {
		int y = UI_LIST_Y + 8 + i * 24;         // 16 px key caps, 8 px apart
		int kw = ui_text_width(&ui_font_small, keys[i]) + 2 * UI_M;
		ui_rrect(UI_M, y, kw, 16, 8, UI_WHITE, 16);
		ui_text_center(&ui_font_small, UI_M + (kw + 1) / 2, ui_caps_top(&ui_font_small, y, 16), keys[i], UI_BLACK);
		ui_text(&ui_font_body, 88, ui_text_top(&ui_font_body, y, 16), what[i], UI_WHITE);
	}
	ui_present_all();
	ui_top("Help", 0);
	ui_hints("L|SETTINGS", 0);
	while(1)
	{
		VBlankIntrWait();
		scanKeys();
		u16 keys = keysDown();
		if (keys & KEY_L) {//return
			return;
		}
	}
}
//---------------------------------------------------------------------------------
void Get_file_size(u32 num,char*str)
{
		u32 filesize;

		filesize = (pFilename_buffer[num].filesize) >>20 ;//M
		sprintf(str,"%4luM",filesize);
		if(filesize ==0)
		{
			filesize = (pFilename_buffer[num].filesize) /1024 ;//K
			sprintf(str,"%4luK",filesize);
		}
		if(filesize ==0)
		{
			filesize = pFilename_buffer[num].filesize  ;
			sprintf(str,"%4luB",filesize);
		}
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
// The new menu (ui/): what the pages show, row by row.
static u32 ui_cur_page = 0xFF;
static TCHAR *ui_path;                  // main()'s currentpath
static const char *ui_menu_title;
static u32 recent_all, recent_sel, recent_top;

// The card's top folder starts with a "Recently played" row: an entry in the
// folder list whose name is this one byte.
#define RECENT_MARK 1
static int is_recent_row(u32 n) { return n < folder_total && pFolder[n].filename[0] == RECENT_MARK; }

static int at_root(void) { return !ui_path || strcmp(ui_path, "/") == 0; }

// The name SD list entry n shows: folders first, then files without extension.
static void sd_name(u32 n, char *out, int size)
{
	if (is_recent_row(n)) { strncpy(out, gl_recently_play, size - 1); out[size - 1] = 0; }
	else if (n < folder_total) { strncpy(out, pFolder[n].filename, size - 1); out[size - 1] = 0; }
	else ui_display_name(pFilename_buffer[n - folder_total].filename, out, size);
}

static void sd_row(u32 show_offset, u32 line, u32 file_select, int scroll)
{
	u32 n = show_offset + line;
	if (n >= folder_total + game_total_SD) { ui_row_clear(line); return; }
	char name[100];
	sd_name(n, name, sizeof name);
	ui_row(line, name, 0, line == file_select, scroll);
}

static void size_text(u32 bytes, char *out)
{
	if (bytes >= 1 << 20) sprintf(out, "%lu MB", bytes >> 20);
	else sprintf(out, "%lu KB", (bytes + 1023) >> 10);
}

static void nor_row(u32 show_offset, u32 line, u32 file_select)
{
	u32 n = show_offset + line;
	if (n >= game_total_NOR) { ui_row_clear(line); return; }
	char name[100], sz[16];
	ui_display_name(pNorFS[n].filename, name, sizeof name);
	size_text(pNorFS[n].filesize, sz);
	ui_row(line, name, sz, line == file_select, 0);
}

// A list page: black, and the top line with where we are.
void Show_page(u32 page)
{
	char t[64];
	ui_cur_page = page;
	ui_bg(0, 0, UI_W, UI_H);
	ui_present_all();
	if (page == NOR_list) {
		u32 used = 0;
		for (u32 i = 0; i < game_total_NOR; i++) used += pNorFS[i].filesize;
		if (game_total_NOR) sprintf(t, "NOR  %lu MB used", used >> 20);
		else strcpy(t, "NOR");
		ui_top(t, 0);
	} else if (at_root()) ui_top("SD", 0);
	else {
		const char *slash = strrchr(ui_path, '/');
		ui_top(slash ? slash + 1 : ui_path, 0);
	}
}

// Full-screen menus: the game's name on top, a plain list.
static void menu_page(void)
{
	char t[100];
	ui_display_name(ui_menu_title, t, sizeof t);
	ui_bg(0, 0, UI_W, UI_H);
	ui_present_all();
	ui_top(t, 1);
}
//---------------------------------------------------------------------------------
void Show_ICON_filename(u32 show_offset,u32 file_select,u32 haveThumbnail)
{
	(void)haveThumbnail;
	if (!(folder_total + game_total_SD)) { ui_list_empty("Nothing in this folder"); return; }
	for (u32 line = 0; line < UI_ROWS; line++) sd_row(show_offset, line, file_select, 0);
}
//---------------------------------------------------------------------------------
void Refresh_filename(u32 show_offset,u32 file_select,u32 updown,u32 haveThumbnail)
{
	(void)haveThumbnail;
	if (updown == 2) {        // moved down: the row above and this one
		if (file_select) sd_row(show_offset, file_select - 1, file_select, 0);
		sd_row(show_offset, file_select, file_select, 0);
	} else {                  // moved up: this row and the one below
		sd_row(show_offset, file_select, file_select, 0);
		if (file_select + 1 < UI_ROWS) sd_row(show_offset, file_select + 1, file_select, 0);
	}
}
//---------------------------------------------------------------------------------
void Show_ICON_filename_NOR(u32 show_offset,u32 file_select)
{
	if (!game_total_NOR) { ui_list_empty("No games in NOR yet"); return; }
	for (u32 line = 0; line < UI_ROWS; line++) nor_row(show_offset, line, file_select);
}
//---------------------------------------------------------------------------------
void Refresh_filename_NOR(u32 show_offset,u32 file_select,u32 updown)
{
	if (updown == 2) {
		if (file_select) nor_row(show_offset, file_select - 1, file_select);
		nor_row(show_offset, file_select, file_select);
	} else {
		nor_row(show_offset, file_select, file_select);
		if (file_select + 1 < UI_ROWS) nor_row(show_offset, file_select + 1, file_select);
	}
}
//---------------------------------------------------------------------------------
void Show_game_num(u32 count,u32 list)
{
	(void)count;
	if (list == NOR_list) ui_hints("L|SD|R|SETTINGS", game_total_NOR ? "A|OPEN" : 0);
	else if (at_root()) ui_hints("R|NOR", (folder_total + game_total_SD) ? "A|OPEN" : 0);
	else ui_hints("R|NOR", (folder_total + game_total_SD) ? "B|BACK|A|OPEN" : "B|BACK");
}
//---------------------------------------------------------------------------------
// Scrolls the selected name through its pill when it doesn't fit: waits a
// second, moves a pixel each loop, then waits at the start again.
void Filename_loop(u32 shift,u32 show_offset,u32 file_select,u32 haveThumbnail)
{
	static int last;
	const u32 pause = 30;
	(void)haveThumbnail;
	if (shift <= pause) { last = 0; return; }
	u32 n = show_offset + file_select;
	if (n >= folder_total + game_total_SD) return;
	char name[100];
	sd_name(n, name, sizeof name);
	if (ui_row_fits(name, 0)) return;
	int cycle = ui_text_width(&ui_font_bold, name) + 28;
	int t = (shift - pause) % (cycle + pause);
	int scroll = t < cycle ? t : 0;
	if (scroll == last) return;
	last = scroll;
	ui_row(file_select, name, 0, 1, scroll);
}
//---------------------------------------------------------------------------------
void Show_MENU_btn()
{
	ui_hints(0, "B|BACK|A|OKAY");
}
//---------------------------------------------------------------------------------
void Show_MENU(u32 menu_select,PAGE_NUM page,u32 havecht,u32 Save_num,u32 is_menu)
{
	static const char *const save_names[] = { "Auto", "SRAM", "EEPROM 8K", "EEPROM 512", "Flash 64K", "Flash 128K" };
	u32 linemax;
	if (page == NOR_list) linemax = 3;
	else linemax = 5 + (havecht && gl_cheat_on);     // cheats only when they can be opened
	if (is_menu) linemax = 1;                         // GB and NES games: play only
	for (u32 line = 0; line < UI_ROWS; line++) {
		if (line >= linemax) { ui_row_clear(line); continue; }
		char value[24] = "";
		const char *label = (page == NOR_list) ? gl_nor_op[line] : gl_rom_menu[line];
		if (page != NOR_list && line == 4)
			sprintf(value, "< %s >", save_names[Save_num <= 5 ? Save_num : 0]);
		if (page != NOR_list && line == 5 && gl_cheat_count)
			sprintf(value, "%d on", gl_cheat_count);
		ui_row(line, label, value, line == menu_select, 0);
	}
}
//------------------------------------------------------------------
// One row of the recently played list: the game's name without its folder.
static void recent_row(u32 line)
{
	u32 n = recent_top + line;
	if (n >= recent_all) { ui_row_clear(line); return; }
	char *path = (char *)p_recently_play[n];
	char *slash = strrchr(path, '/');
	char name[100];
	ui_display_name(slash ? slash + 1 : path, name, sizeof name);
	ui_row(line, name, 0, n == recent_sel, 0);
}

static void recent_draw(void)
{
	ui_bg(0, 0, UI_W, UI_H);
	ui_present_all();
	ui_top(gl_recently_play, 1);
	if (!recent_all) ui_list_empty(gl_no_game_played);
	else for (u32 line = 0; line < UI_ROWS; line++) recent_row(line);
	ui_hints(0, recent_all ? "B|BACK|A|PLAY" : "B|BACK");
}

void Show_game_name(u32 total,u32 Select)
{
	(void)total; (void)Select;
	recent_draw();
}
//---------------------------------------------------------------------------------
u32  get_count(void)
{
	u32 res;
	u32 count=0;
	u8 buf[512];	
	res = f_open(&gfile,"/SAVER/Recently play.txt", FA_READ);	
	if(res == FR_OK)//have a play file
	{
		f_lseek(&gfile, 0x0);
		memset(buf,0x00,512);
		while(f_gets(buf, 512, &gfile) != NULL)
		{		
			//DrawHZText12(buf, 32, 1+16, showy, name_color,1);
			Trim(buf);
			if(buf[0] != '/') break;
			memset(p_recently_play[count],0x00,512);
			dmaCopy(buf,&(p_recently_play[count]), 512);		
			memset(buf,0x00,512);
			count++;
			if(count==10)break;
		}
	}
	f_close(&gfile);
	return count;
}
//---------------------------------------------------------------------------------
u32 show_recently_play(void)
{
	u32 return_val = 0xBB;
	recent_all = get_count();
	recent_sel = recent_top = 0;
	recent_draw();
	setRepeat(15,1);
	while(1)
	{
		VBlankIntrWait();
		VBlankIntrWait();
		scanKeys();
		u16 keysrepeat = keysDownRepeat();
		u16 keysup = keysUp();
		u16 keysdown = keysDown();             // A on press: it may still be held from opening the list
		u32 old = recent_sel, old_top = recent_top;
		if ((keysrepeat & KEY_DOWN) && recent_sel + 1 < recent_all) recent_sel++;
		else if ((keysrepeat & KEY_UP) && recent_sel) recent_sel--;
		else if (keysup & KEY_B) break;
		else if ((keysdown & KEY_A) && recent_all) { return_val = recent_sel; break; }
		if (recent_sel < recent_top) recent_top = recent_sel;
		if (recent_sel >= recent_top + UI_ROWS) recent_top = recent_sel - UI_ROWS + 1;
		if (recent_top != old_top) for (u32 line = 0; line < UI_ROWS; line++) recent_row(line);
		else if (recent_sel != old) {
			recent_row(old - recent_top);
			recent_row(recent_sel - recent_top);
		}
		ShowTime(SD_list, 1);
	}
	ui_cur_page = 0xFF;                    // the list page needs drawing again
	return return_val;
}
//------------------------------------------------------------------
void Make_recently_play_file(TCHAR* path,TCHAR* gamefilename)
{
	u32 res;
	u32 i;
	u32  count;
	int get=1;
	u8 buf[512];	
	
	//res=f_chdir("/SAVER");
	//is in SAVER
	count = get_count();
		
	memset(buf,0x00,512);
	if(strcmp(path,"/") ==0){		
		sprintf(buf,"%s%s",path,gamefilename);	
	}
	else{
		sprintf(buf,"%s/%s",path,gamefilename);	
	}	

	for(i=0;i<count;i++)
	{
		get = strcmp(buf,p_recently_play[i]) ;
		if(get==0)
		{
			u32 j;
			for(j=i;j>0;j--){
				memset(p_recently_play[j],0x00,512);
				dmaCopy(&(p_recently_play[j-1]),&(p_recently_play[j]), 512);					
			}
			break;			
		}
	}	
	
	if(get != 0){
		if(count==10){
			for(i=9;i>0;i--){
				memset(p_recently_play[i],0x00,512);
				dmaCopy(&(p_recently_play[i-1]),&(p_recently_play[i]), 512);	
			}		
		}
		else if(count){
			for(i=count;i>0;i--){
				memset(p_recently_play[i],0x00,512);
				dmaCopy(&(p_recently_play[i-1]),&(p_recently_play[i]), 512);	
			}
		}	
	}
	dmaCopy(buf,&(p_recently_play[0]), 512);	//write first one
		
	res = f_open(&gfile,"Recently play.txt", FA_WRITE | FA_OPEN_ALWAYS);
	if(res == FR_OK)
	{	
		f_lseek(&gfile, 0x0000);
		for(i=0;i<count+1;i++){			
			res=f_printf(&gfile, "%s\n", p_recently_play[i]);
		}
		f_close(&gfile);
	}
}
//---------------------------------------------------------------------------------
void init_FAT_table(void)
{
	//memset(FAT_table_buffer,0,0x200);
	FAT_table_buffer[0] = 0x00000000;
	CpuFastSet( FAT_table_buffer, FAT_table_buffer, FILL | (FAT_table_size/4));
	FAT_table_buffer[2] = 0xFFFFFFFF;
}
//---------------------------------------------------------------------------------
u32 Check_game_save_FAT(TCHAR *filename,u32 game_save_rts)
{
	u32 res;
	//u32 ret;
	FIL file;
	u32 *FAT_table_P;
	u32 getcluster;
	u32 getcluster_old;
	u32 cluster_num = 0;
	u32 lastest_cluster;

	res = f_open(&file, filename, FA_READ);

	if(res != FR_OK)
			return 0xffffffff;


	#ifdef DEBUG
		//DEBUG_printf("first clust %x;  sec=%x ",(&file)->obj.sclust,	ClustToSect(&EZcardFs,(&file)->obj.sclust)	);
		//DEBUG_printf("fs->fs_type %x",(&EZcardFs)->fs_type);
	#endif
	if((&EZcardFs)->fs_type == FS_FAT16)
	{
		lastest_cluster = 0xFFFF;
	}
	else{
		lastest_cluster = 0xFFFFFF7;
	}
	getcluster =  (&file)->obj.sclust;

	if(game_save_rts == 1)
	{
		FAT_table_P = FAT_table_buffer;
	}
	else if	(game_save_rts == 2)
	{
		FAT_table_P = FAT_table_buffer+ FAT_table_SAV_offset/4;
	}
	else
	{
		FAT_table_P = FAT_table_buffer+ FAT_table_RTS_offset/4;
	}	


	*FAT_table_P = 0x00000000;
	FAT_table_P++;
	*FAT_table_P = (ClustToSect(&EZcardFs,getcluster));
	FAT_table_P++;

	getcluster_old = getcluster;
	do {
		getcluster =  Get_NextCluster(&(&file)->obj,getcluster);
		cluster_num++;
		if(getcluster != (getcluster_old+1)) {
			#ifdef DEBUG
				//DEBUG_printf("getcluster = %x",getcluster);
			#endif
			*FAT_table_P = (cluster_num * (&EZcardFs)->csize);//sector_per_cluster
			FAT_table_P++;
			*FAT_table_P = (ClustToSect(&EZcardFs,getcluster));//getcluster;
			FAT_table_P++;
		}
		getcluster_old = getcluster;
	} while(getcluster < lastest_cluster);
	*--FAT_table_P = 0x0;
	*--FAT_table_P = 0xffffffff;

	f_close(&file);
	return 0;
}
//---------------------------------------------------------------------------------
u32 IWRAM_CODE Loadsavefile(TCHAR *filename)
{
	UINT ret;
	UINT filesize;
	UINT left;
	FIL file;

	switch(f_open(&file, filename, FA_READ))
	{
		case FR_OK:
		{
			filesize = f_size(&file);
			if(filesize > 128*1024)
				filesize = 128*1024;

			SetRampage(0x0);
			
			if(filesize>64*1024)
			{
		      f_read(&file, pReadCache, 64*1024, (UINT *)&ret);
					WriteSram(SRAMSaver, pReadCache , 64*1024 );
					SetRampage(0x10);
					left = filesize - 64*1024 ;
		      f_read(&file, pReadCache, left, (UINT *)&ret);
					WriteSram(SRAMSaver, pReadCache , left );
			}
			else
			{
				f_read(&file, pReadCache, filesize, (UINT *)&ret);
				WriteSram(SRAMSaver,pReadCache,filesize);
			}
	    f_close(&file);
	    SetRampage(0x0);
	    return 1;
    }
    default:
			return false;
  }
}
//---------------------------------------------------------------------------------
u32 IWRAM_CODE LoadRTSfile(TCHAR *filename)
{
	UINT ret;
	UINT filesize;
	FIL file;
	u32 page;

	switch(f_open(&file, filename, FA_READ))
	{
		case FR_OK:
		{
			filesize = f_size(&file);
			if(filesize > 0x70000)
				filesize = 0x70000;

			for(page = 0x40;page<0xB0;page += 0x10)
			{
				SetRampage(page);
				f_read(&file, pReadCache, 64*1024, (UINT *)&ret);
				WriteSram(SRAMSaver, pReadCache , 64*1024 );	
			}
	    f_close(&file);
	    SetRampage(0x0);
	    return 1;
    }
    default:
			return false;
  }
}
//---------------------------------------------------------------------------------
u32 SavefileWrite(TCHAR *filename,u32 savesize)
{
	FIL file;
	if(savesize==0) return 0xff;
	u32 ret=f_open(&file, filename, FA_WRITE | FA_CREATE_ALWAYS);
	switch(ret)
	{
		case FR_OK:
		{
			int i;
			unsigned int written;
			memset(pReadCache,0xFF,0x200*4);

			if(savesize < 0x800)
			{
				for(i=0;i<(savesize+0x1FF)/0x200 ;i++)
				{
		      f_write(&file, pReadCache, 0x200, &written);
		      if(written != 0x200) break;
		    }	
			}
			else
			{
				for(i=0;i<(savesize+0x1FF)/0x800 ;i++)
				{
		      f_write(&file, pReadCache, 0x200*4, &written);
		      if(written != 0x200*4) break;
		    }
		  }
	    
	    f_close(&file);

	     return 1;
    }
    break;
    default:
			return false;
  }
}
//---------------------------------------------------------------
u8 Check_saveMODE(u8 gamecode[])
{
	u32 i;
	BYTE savemode = 0x10;
	dmaCopy((void*)saveMODE_table, (void*)pReadCache, sizeof(saveMODE_table));
	for(i=0;i<3000;i++)
	{
		if( memcmp( ((SAVE_MODE_*)pReadCache)[i].gamecode,"FFFF",4) ==0)
		{			
			break;
		}	
		else if(  memcmp( ((SAVE_MODE_*)pReadCache)[i].gamecode,gamecode,4) ==0 )
		{
			savemode = ((SAVE_MODE_*)pReadCache)[i].savemode;
			break;
		}
	}
	return savemode;
}
//---------------------------------------------------------------
u32 IWRAM_CODE Loadfile2PSRAM(TCHAR *filename)
{
	UINT  ret;
	u32 filesize;
	u32 res;
	u32 blocknum;
	char msg[20];
	
	u32 Address;
	vu16 page=0;
	SetPSRampage(page);
	
	res = f_open(&gfile, filename, FA_READ);
	if(res == FR_OK)
	{
				filesize = f_size(&gfile);	

		f_lseek(&gfile, 0x0000);
		for(blocknum=0x0000;blocknum<filesize;blocknum+=0x20000)
		{		
						sprintf(msg,"%lu / %lu Mbit",(blocknum)/0x20000,filesize/0x20000);
			ui_progress(blocknum, filesize, msg);
			f_read(&gfile, pReadCache, 0x20000, &ret);//pReadCache max 0x20000 Byte
			
			if((gl_reset_on==1) || (gl_rts_on==1) || (gl_sleep_on==1) || (gl_cheat_on==1))		    
			{
				PatchInternal((u32*)pReadCache,0x20000,blocknum);
			}
						
			Address=blocknum;
			while(Address>=0x800000)
			{
				Address-=0x800000;
				page+=0x1000;
			}

			SetPSRampage(page);
			dmaCopy((void*)pReadCache,PSRAMBase_S98+Address, 0x20000);
			page = 0;
		}
		f_close(&gfile);
		SetPSRampage(0);
		return 0;
	}
	else
	{
		return 1;
	}	
	
}
//---------------------------------------------------------------------------------
void CheckLanguage(void)
{
	//read setting
	gl_select_lang =  Read_SET_info(0);
	if( (gl_select_lang != 0xE1E1) && (gl_select_lang != 0xE2E2))
	{
		gl_select_lang = 0xE1E1;
	}
	
	if(gl_select_lang == 0xE1E1)//english
	{
		LoadEnglish();
	}
	else//ÖÐÎÄ
	{
		LoadChinese();
	}
}
//---------------------------------------------------------------------------------
void CheckSwitch(void)
{
	gl_reset_on = Read_SET_info(1);
	gl_rts_on = Read_SET_info(2);
	gl_sleep_on = Read_SET_info(3);
	gl_cheat_on = Read_SET_info(4);
	if( (gl_reset_on != 0x0) && (gl_reset_on != 0x1))
	{
		gl_reset_on = 0x0;
	}
	if( (gl_rts_on != 0x0) && (gl_rts_on != 0x1))
	{
		gl_rts_on = 0x0;
	}
	if( (gl_sleep_on != 0x0) && (gl_sleep_on != 0x1))
	{
		gl_sleep_on = 0x0;
	}
	if( (gl_cheat_on != 0x0) && (gl_cheat_on != 0x1))
	{
		gl_cheat_on = 0x0;
	}	
	
	gl_engine_sel = Read_SET_info(11);
	if( (gl_engine_sel != 0x0) && (gl_engine_sel != 0x1))
	{
		gl_engine_sel = 0x1;
	}
	
	gl_show_Thumbnail = Read_SET_info(12);
	if( (gl_show_Thumbnail != 0x0) && (gl_show_Thumbnail != 0x1))
	{
		gl_show_Thumbnail = 0x0;
	}
	
	gl_ingame_RTC_open_status = Read_SET_info(13);
	if( (gl_ingame_RTC_open_status != 0x0) && (gl_ingame_RTC_open_status != 0x1))
	{
		gl_ingame_RTC_open_status = 0x1;
	}
}
//---------------------------------------------------------------------------------
void ShowTime(u32 page_num ,u32 page_mode)
{
	u8 datetime[3];
	(void)page_num; (void)page_mode;
	rtc_enable();
	rtc_gettime(datetime);
	rtc_disenable();
	delay(5);
	u8 HH = UNBCD(datetime[0]&0x3F);
	u8 MM = UNBCD(datetime[1]&0x7F);
	if(HH >23)HH=0;
	if(MM >59)MM=0;
	ui_clock(HH, MM, 0);
}
//---------------------------------------------------------------
u32 IWRAM_CODE LoadEMU2PSRAM(TCHAR *filename,u32 is_EMU)
{
	UINT  ret;
	u32 filesize;
	u32 res;
	u32 blocknum;
	char msg[20];
	
	u32 Address;
	vu16 page=0;
	SetPSRampage(page);
	
	u32 rom_start_address=0;
	switch(is_EMU)
	{
		case 1://gbc
		case 2://gb	
			dmaCopy((void*)jagoombacolor_gba,pReadCache, jagoombacolor_gba_size);
			dmaCopy((void*)pReadCache,PSRAMBase_S98, jagoombacolor_gba_size);
			rom_start_address = jagoombacolor_gba_size;
			break;
		case 3://nes
			dmaCopy((void*)pocketnes_gba,pReadCache, pocketnes_gba_size);
			dmaCopy((void*)pReadCache,PSRAMBase_S98, pocketnes_gba_size);
			rom_start_address = pocketnes_gba_size+0x30;
			break;
		default:
			break;	
	}
	
	res = f_open(&gfile, filename, FA_READ);
	if(res == FR_OK)
	{
		filesize = f_size(&gfile);	
		
		if(is_EMU==3){//nes pocketnes_2013_07_01
			*(vu32*)pReadCache = 0x45564153;
			*((vu32*)pReadCache+1) = 0x0;
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + rom_start_address -0x30, 0x8);				
			*(vu32*)pReadCache = filesize;
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + rom_start_address -0x10, 0x4);
			
			*(vu32*)pReadCache = 0x709346c0;//usr rtc
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + 0x1EA0, 0x4);	
			
		}
		/*else{
			*(vu32*)pReadCache = 0x46c046c0;
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + 0x3AA0, 0x4);	//exit no sram write
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + 0x39F8, 0x4);	//L R no write
			*(vu32*)pReadCache = 0x1C2246c0;//usr rtc
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + 0x830, 0x4);				
		}*/ 
		//new goomba.h get from https://github.com/Sterophonick/SimpleLight/tree/master/emusrc/goombacolor
		//thank you for Sterophonick changes it
			
			

		f_lseek(&gfile, 0x0000);
		for(blocknum=0x0000;blocknum<filesize;blocknum+=0x20000)
		{		
						sprintf(msg,"%lu Mbit",(blocknum)/0x20000);
			ui_progress(blocknum, filesize, msg);
			//f_lseek(&gfile, blocknum);
			f_read(&gfile, pReadCache, 0x20000, &ret);//pReadCache max 0x20000 Byte
						
			Address=blocknum;
			while(Address>=0x800000)
			{
				Address-=0x800000;
				page+=0x1000;
			}
			SetPSRampage(page);
			dmaCopy((void*)pReadCache,PSRAMBase_S98 + rom_start_address + Address, 0x20000);
			
			page = 0;
		}
		f_close(&gfile);
		SetPSRampage(0);
		return 0;
	}
	else
	{
		return 1;
	}	
	
	return 0;
}
//---------------------------------------------------------------------------------
extern u16 SET_info_buffer [0x200]EWRAM_BSS;
void save_set_info_SELECT(void)
{
	u32 address;
	for(address=0;address < 12;address++)
	{
		SET_info_buffer[address] = Read_SET_info(address);
	}
	SET_info_buffer[12] = gl_show_Thumbnail;
	//save to nor 
	Save_SET_info(SET_info_buffer,0x200);
}
//---------------------------------------------------------------------------------
//Sort folder
void Sort_folder(folder_total)
{
	u32 ret;
	u32 i;
	int get;
	if(folder_total>1)
	{
		for(ret=0;ret<folder_total-1;ret++)
		{
			for(i=0;i<folder_total-ret-1;i++)
			{
				get = strcmp(pFolder[i].filename,pFolder[i+1].filename) ;
				if(get>0)
				{
					dmaCopy(&pFolder[i+1],&(pFilename_temp.filename),sizeof(FM_Folder_FS));
					dmaCopy(&pFolder[i],&pFolder[i+1],sizeof(FM_Folder_FS));
					dmaCopy(&(pFilename_temp.filename),&pFolder[i],sizeof(FM_Folder_FS));					
				}
			}
		}
	}
}
//---------------------------------------------------------------------------------
//Sort file 
void Sort_file(game_total_SD)
{
	u32 ret;
	u32 i;
	int get;
	if(game_total_SD>1)
	{
		for(ret=0;ret<game_total_SD-1;ret++)
		{
			for(i=0;i<game_total_SD-ret-1;i++)
			{
				get = strcmp(pFilename_buffer[i].filename,pFilename_buffer[i+1].filename) ;
				if(get>0)
				{
					dmaCopy(&pFilename_buffer[i+1],&pFilename_temp,sizeof(FM_FILE_FS));
					dmaCopy(&pFilename_buffer[i],&pFilename_buffer[i+1],sizeof(FM_FILE_FS));
					dmaCopy(&pFilename_temp,&pFilename_buffer[i],sizeof(FM_FILE_FS));					
				}
			}
		}
	}	
}	
//---------------------------------------------------------------------------------
u32 Load_Thumbnail(TCHAR *pfilename_pic)
{
  u32 rett;
  u32 res;
  TCHAR picpath[30];
	
	res = f_open(&gfile, pfilename_pic, FA_READ);
	if(res == FR_OK)
	{
		f_lseek(&gfile, 0xAC);
		f_read(&gfile, GAMECODE, 4, (UINT *)&rett);
		f_close(&gfile);
					
		memset(picpath,00,30);
		sprintf(picpath,"/IMGS/%c/%c/%c%c%c%c.bmp",GAMECODE[0],GAMECODE[1],GAMECODE[0],GAMECODE[1],GAMECODE[2],GAMECODE[3]);						
		res = f_open(&gfile,picpath, FA_READ);
		if(res == FR_OK)
		{
			f_read(&gfile, pReadCache+0x10000, 0x4B38, &rett);			
			f_close(&gfile);	
			return 1;												
		}		
				
	}			
	return 0;	
}
//---------------------------------------------------------------------------------
//Delete file
void SD_list_L_START(u32 show_offset,u32 file_select,u32 folder_total)
{
	char name[100];
	ui_display_name(pFilename_buffer[show_offset+file_select-folder_total].filename, name, sizeof name);
	ui_confirm(gl_LSTART_help, name, "Delete this file from the SD card?", "B|CANCEL|A|DELETE");
	while(1){
		VBlankIntrWait();
		scanKeys();
		u16 keysdown  = keysDown();
		if (keysdown & KEY_A) {
			TCHAR *pdelfilename;
			pdelfilename = pFilename_buffer[show_offset+file_select-folder_total].filename;
			f_unlink(pdelfilename);
			break;
		}
		else if(keysdown & KEY_B){
			break;
		}
	}
	ui_cur_page = 0xFF;
}
//---------------------------------------------------------------------------------
u32 Check_file_type(TCHAR *pfilename)
{
	u32 strlen8 = strlen(pfilename) ;
	//u32 is_EMU;
	if(!strcasecmp(&(pfilename[strlen8-3]), "gba"))
	{
		return 0;
	}	
	else if(!strcasecmp(&(pfilename[strlen8-3]), "gbc"))
	{
    return 1;
	}
	else if(!strcasecmp(&(pfilename[strlen8-2]), "gb"))
	{
    return 2;
	}
	else if(!strcasecmp(&(pfilename[strlen8-3]), "nes"))
	{
    return 3;
	}
	else 
	{
		return 0xff;
	}	
}
//---------------------------------------------------------------------------------
void Show_error_num(u8 error_num)
{
	const char *msg;
	switch(error_num)
	{
		case 0x0: msg = gl_error_0; break;
		case 0x1: msg = gl_error_1; break;
		case 0x2: msg = gl_error_2; break;
		case 0x3: msg = gl_error_3; break;
		case 0x4: msg = gl_error_4; break;
		case 0x5: msg = gl_error_5; break;
		case 0x6: msg = gl_error_6; break;
		default: msg = "Error"; break;
	}
	ui_toast(msg, UI_BAD);
	wait_btn();
	ui_cur_page = 0xFF;
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
// Program entry point
//---------------------------------------------------------------------------------
int main(void) {

	irqInit();
	irqEnable(IRQ_VBLANK);

	REG_IME = 1;

	u32 res;
	u32 game_folder_total;
	u32 file_select;
	u32 show_offset;
	u32 updata;
	u32 continue_MENU;
	PAGE_NUM page_num=SD_list;
	u32 page_mode;
	u32 shift;
	u32 short_filename=0;
	
	u8 error_num;

	gl_currentpage = 0x8002 ;//kernel mode

	SetMode (MODE_3 | BG2_ENABLE );
	
	SD_Disable();	
	Set_RTC_status(1);
		
	//check FW
	u16 Built_in_ver = 9;   //Newest_FW_ver
	u16 Current_FW_ver = Read_FPGA_ver();

	if((Current_FW_ver < Built_in_ver) || (Current_FW_ver == 99))//99 is test ver
	{
		Check_FW_update(Current_FW_ver,Built_in_ver);
	}
	
		ui_boot(0);
	CheckLanguage();	
	CheckSwitch();

	res = f_mount(&EZcardFs, "", 1);
	if( res != FR_OK)
	{
				ui_message(gl_init_error, gl_power_off, UI_BAD);
		while(1);
	}
	else
	{
				ui_boot(gl_Loading);
	}
	VBlankIntrWait();	

	f_chdir("/");
		TCHAR currentpath[MAX_path_len];
	ui_path = currentpath;
	memset(currentpath,00,MAX_path_len);
	memset(currentpath_temp,0x00,MAX_path_len);
	folder_select = 1;
	memset(p_folder_select_show_offset,0x00,100);
	memset(p_folder_select_file_select,0x00,100);
	
	res = f_getcwd(currentpath, sizeof currentpath / sizeof *currentpath);

	Read_NOR_info();	
	gl_norOffset = 0x000000;
	game_total_NOR = GetFileListFromNor();//initialize to prevent direct writes to NOR without page turning
	if(game_total_NOR==0)
	{
		memset(pNorFS,00,sizeof(FM_NOR_FS)*MAX_NOR);
		Save_NOR_info(pNorFS,sizeof(FM_NOR_FS)*MAX_NOR);
	}

refind_file:
	

	if(page_num== SD_list)
	{
		folder_total = 0;
		game_total_SD = 0; 

		res = f_opendir(&dir,currentpath);
		if (res == FR_OK)
		{
			while(1)
			{
				res = f_readdir(&dir, &fileinfo);                   //read next
				//DEBUG_printf("=%x %s %x %x",res, fileinfo.fname,fileinfo.fname[0],fileinfo.fattrib);
				//wait_btn();								
				if (res != FR_OK || fileinfo.fname[0] == 0) break;

				if(	(fileinfo.fattrib == AM_DIR) || (fileinfo.fattrib == 0x30))//DIR and exFAT dir
				{
					memcpy(pFolder[folder_total].filename,fileinfo.fname,100);
					pFolder[folder_total++].filename[99] = 0;
					if ( folder_total > MAX_folder )//cut
	      		break;
				}
				else if(	fileinfo.fattrib == AM_ARC)
				{
					memcpy(pFilename_buffer[game_total_SD].filename,fileinfo.fname,100);
					pFilename_buffer[game_total_SD].filename[99] = 0;
					pFilename_buffer[game_total_SD++].filesize = fileinfo.fsize;
	    		if ( game_total_SD > MAX_files )//cut
	      		break;
				}
			}
		}
		f_closedir(&dir);
		
		game_folder_total = folder_total + game_total_SD;
		
				Sort_folder(folder_total);//folder
		Sort_file(game_total_SD);//file

		// "Recently played" is the first row of the card's top folder
		if(strcmp(currentpath,"/")==0 && folder_total < MAX_folder)
		{
			memmove(&pFolder[1], &pFolder[0], folder_total*sizeof(FM_Folder_FS));
			pFolder[0].filename[0] = RECENT_MARK;
			pFolder[0].filename[1] = 0;
			folder_total++;
			game_folder_total++;
		}
  }
  else
  {
  	Read_NOR_info();
 		gl_norOffset = 0x000000;
		game_total_NOR = GetFileListFromNor();
  }
  
  if(folder_select){
		file_select = p_folder_select_file_select[folder_select];
		show_offset = p_folder_select_show_offset[folder_select];
  }
  else{	
		file_select = 0;
		show_offset = 0;
	}
	continue_MENU = 0;
	
	u32 haveThumbnail;
	u32 is_GBA_old=0;
	u32 is_GBA;
	
	u32 play_re;
	play_re = 0xBB;
//NOR_list:
//SD_list:
re_showfile:
	
	shift =0;
	page_mode=0;
  updata=1;
  u32 key_L=0;
	setRepeat(5,1);
	
		if(page_num==SD_list)
	{
		Show_page(SD_list);
	}
	while(1)
	{
		while(1)//2
		{
			VBlankIntrWait();
			VBlankIntrWait();			
			if((shift==0) || (gl_show_Thumbnail==0)){
				short_filename = 0;				
			}
			if(shift==0){
				dwName =0;
			}			
			shift++;
			
			haveThumbnail = 0;
			is_GBA = 0;
			
			// (box art removed)
	    if(updata==1){//reshow all
	    	if(page_num==SD_list)
	    	{
	    			    		if(ui_cur_page != SD_list) Show_page(SD_list);
	    		Show_ICON_filename(show_offset,file_select,0);
	    		    		
	    	}
	    	else if(page_num==SET_win)//set windows
	    	{
					DrawPic((u16*)gImage_SET, 0, 0, 240, 160, 0, 0, 1);
					res =Setting_window();
										if(res==0){
						Show_page(NOR_list);
						page_num = NOR_list;//NOR
					}
					else{
						DrawPic((u16*)gImage_HELP, 0, 0, 240, 160, 0, 0, 1);
						page_num = HELP;//HELP
					}
					goto re_showfile;
	    	}
	    	else if(page_num==HELP)//HELP windows
	    	{
					DrawPic((u16*)gImage_HELP, 0, 0, 240, 160, 0, 0, 1);
					Show_help_window();
					DrawPic((u16*)gImage_SET, 0, 0, 240, 160, 0, 0, 1);
					page_num = SET_win;//	
					goto re_showfile;
	    	}
	    	else
	    	{    		
	      		      	if(ui_cur_page != NOR_list) Show_page(NOR_list);
	    		//ClearWithBG((u16*)gImage_NOR,0, 0, 90, 20, 1);  //  		
	    		//ClearWithBG((u16*)gImage_NOR,185+6, 3, 6*7, 16, 1);
	    		//ClearWithBG((u16*)gImage_NOR,0, 20, 240, 160-20, 1);
					Show_ICON_filename_NOR(show_offset,file_select);			    		
	    	}
	    	Show_game_num(file_select+show_offset+1,page_num);
	  	}
	  	else if(updata >1){
	    	if(page_num==NOR_list)
	    	{
										Refresh_filename_NOR(show_offset,file_select,updata);
	    	}
	    	else
	    	{
	    			    		Refresh_filename(show_offset,file_select,updata,0);
	    	}
	    	Show_game_num(file_select+show_offset+1,page_num );
	  	}
	  	
	  	// (box art removed)
			if(continue_MENU) break;
			if(page_num==SD_list){
				if(game_folder_total)
					Filename_loop(shift,show_offset,file_select,short_filename);
			}
				
	    updata=0;
			scanKeys();
			u16 keysdown  = keysDown();
			u16 keys_released = keysUp();
			u16 keysrepeat = keysDownRepeat();

			u32 list_game_total;
			if(page_num==NOR_list)
			{
				list_game_total = game_total_NOR;
			}
			else
			{
				list_game_total = game_folder_total;
			}

			if (keysrepeat  & KEY_DOWN) {
				if (file_select + show_offset+1 < (list_game_total )) {
	        	        if ( file_select > UI_ROWS-2 ){
	          if ( file_select == UI_ROWS-1 ) {
	            show_offset++;
	            updata=1;
	          }
	        }else{
	          file_select++;
	          updata=2;
	        }
					shift = 0;
				}
			}
			else if(keysrepeat & KEY_UP)
			{
				if (file_select ) {
					file_select--;
					updata=3;
				}else{
					if (show_offset){
						show_offset--;
						updata=1;
					}
				}
				shift = 0;
			}
			else if(keysrepeat & KEY_LEFT)
			{
		    if ( show_offset )
		    {
		      		      if ( show_offset > UI_ROWS-1 )
		        show_offset -= UI_ROWS;
		      else
		        show_offset = 0;

		      updata=1;
		    }
		    else{
		    	if(file_select){
		    		file_select=0;
		    		updata=1;
		   	 	}
		    }
		    shift = 0;
			}
			else if(keysrepeat & KEY_RIGHT)
			{
	      	      if ( show_offset + UI_ROWS < list_game_total )
	      {
	        if ( show_offset + 2*UI_ROWS <= list_game_total )
	          show_offset += UI_ROWS;
	        else
	          show_offset = list_game_total - UI_ROWS;

					updata=1;
	      }
	      shift = 0;
			}
			else if(keysdown & KEY_L)
			{
				key_L = 1;
				if(page_num)
				{
	      	file_select = 0;
	      	show_offset = 0;
	      		      	updata=1;
	      	Show_page(SD_list);
	      	folder_select=1;
	    	}
				page_num = SD_list;	
				shift = 0;			
			}
			else if(keys_released & KEY_L)
			{
				key_L = 0;
			}
			else if(keysdown & KEY_R)
			{			
	      if(page_num==HELP)continue;
				page_num ++;
								if(page_num==NOR_list)Show_page(NOR_list);
				updata=1;
				folder_select=0;
				shift = 0;
				goto refind_file;
			}   
			else if(keysdown & KEY_B)//return
			{
				if(page_num == SD_list)
				{
	   			//res = f_getcwd(currentpath, sizeof currentpath / sizeof *currentpath);
	   			if(strcmp(currentpath,"/") !=0 ){		
		    		dmaCopy(currentpath, currentpath_temp, MAX_path_len);
		    		TCHAR *p=strrchr(currentpath_temp, '/');
		    		memset(currentpath,0x00,MAX_path_len);
		    		strncpy(currentpath, currentpath_temp, p-currentpath_temp);
		    		if(currentpath[0]==0) currentpath[0]='/';
		    		
						res=f_chdir(currentpath);
						if(res != FR_OK){
							error_num = 10;
							Show_error_num(error_num);
							goto re_showfile;
						}						
						
						p_folder_select_show_offset[folder_select] = 0;//clean
						p_folder_select_file_select[folder_select] = 0;//clean
						if(folder_select){
							folder_select--;
						}												
				    goto refind_file;
			    }
		  	}
			}
			// (box art removed)	
			else if(keysdown & KEY_A)
			{
				if(page_num==SD_list){
					//res = f_getcwd(currentpath, sizeof currentpath / sizeof *currentpath);		
		      		      if( show_offset+file_select <  folder_total)
		      {
		      	if(is_recent_row(show_offset+file_select)) {
						play_re=show_recently_play();
						if(play_re==0xBB){
							goto refind_file;//KEY B
						}
						page_mode = 0x1;
						break;
					}	   				
	   				if(strcmp(currentpath,"/") !=0){	
	   					sprintf(currentpath,"%s%s",currentpath,"/");
						}
		      	sprintf(currentpath,"%s%s",currentpath,pFolder[show_offset+file_select].filename);
		      	
						res=f_chdir(currentpath);
						if(res != FR_OK){
							error_num = 0;
							Show_error_num(error_num);
							goto re_showfile;
						}	
											
						p_folder_select_show_offset[folder_select] = show_offset;
						p_folder_select_file_select[folder_select] = file_select;
						folder_select++;

			      goto refind_file;
			    }
		      else{   //SD_list file
						break;
					}
				}
				else{   //NOR gba file
					if(game_total_NOR){
						break;
					}
				} 
					
			}		
			else if(keysdown & (KEY_START)  ) 
			{
				if(page_num==SD_list){//only work on sd list								
					if(key_L)
					{
						if(show_offset+file_select >= folder_total){
							SD_list_L_START(show_offset,file_select,folder_total);
							goto refind_file;	
						}				
					}
					else{//only START //Recently played							
						play_re=show_recently_play();
						if(play_re==0xBB){
							goto refind_file;//KEY B
						}
						else{
							page_mode = 0x1;
							break;
						}
					}
				}
			}
				
			ShowTime(page_num,page_mode);

		}	//2

		continue_MENU = 0;
		//press A, show boot MENU;
		TCHAR *pfilename;
		
		if(play_re==0xBB){
			if(page_num==SD_list){
				pfilename = pFilename_buffer[show_offset+file_select-folder_total].filename;
			}
			else{
				pfilename = pNorFS[show_offset+file_select].filename;
			}
		}
		else{		
			u8 *p=strrchr(p_recently_play[play_re], '/');
			strncpy(currentpath_temp, currentpath, 256);//old
			memset(currentpath,00,256);
			strncpy(currentpath, p_recently_play[play_re], p-p_recently_play[play_re]);
			if(currentpath[0]==0){
				currentpath[0] = '/';
			}			
			memset(current_filename,00,200);
			strncpy(current_filename, p+1, 100);//remove directory path	
			pfilename = current_filename;						
		}		

		u8 Save_num=0;//save tpye: auto
		u8 old_Save_num=0;		
		u32 havecht;	
		u32 MENU_line=0   ;
		u32 re_menu=1;
		u32 MENU_max;		
		u32 is_EMU=Check_file_type(pfilename);
		if(is_EMU == 0xff) 
		{
			goto re_showfile;
		}							
		else if(is_EMU)
		{
			havecht = 0;
			Save_num = 0xF;
			MENU_max = 0;
		}
		else{
			res=f_chdir(currentpath);//can open  re list game
			havecht = Check_cheat_file(pfilename);	
			old_Save_num = Check_mde_file(pfilename);	
			Save_num	= old_Save_num;
			MENU_max=(page_num==NOR_list)?2:(4+ ((gl_cheat_on==1)? ((havecht>0)?1:0):0) );
		}
		
				re_show_menu:
		ui_menu_title = pfilename;
		menu_page();
		Show_MENU_btn();			
		while(1)//3
		{
			if(re_menu)
			{				
				Show_MENU(MENU_line,page_num, ((havecht>0)?1:0),Save_num,is_EMU);								
			}
			VBlankIntrWait();
			
	    re_menu=0;
			scanKeys();
			u16 keysdown  = keysDown();
			u16 keysup  = keysUp();
			u16 keys_released = keysUp();

			if (keysdown & KEY_DOWN) {
				if (MENU_line < MENU_max) {
	       	MENU_line++;
	        re_menu=1;
				}
				else if(MENU_line == MENU_max){
	        MENU_line=0;
	        re_menu=1;	
				}
			}
			else if(keysdown & KEY_UP)
			{
				if (MENU_line ) {
					MENU_line--;
					re_menu=1;
				}
				else if(MENU_line == 0){
					MENU_line=MENU_max;
					re_menu=1;
				}
			}
			else if(keysup & KEY_B)
			{
								gl_cheat_count = 0;
				ui_cur_page = 0xFF;
				if(play_re!=0xBB){
					strncpy(currentpath, currentpath_temp, 256);//
				}
				f_chdir(currentpath);//return to old folder
				goto re_showfile;
			}
			else if(keysdown & KEY_LEFT)
			{
				if(MENU_line==4){//save type
					if(Save_num){
						Save_num--;
						re_menu=1;
						
					}
				}
			}
			else if(keysdown & KEY_RIGHT)
			{
				if(MENU_line==4){//save type
					if(Save_num<5){
						Save_num++;	
						re_menu=1;
						
					}
				}
			}	
			else if(keysdown & KEY_L)
			{
				key_L = 1;		
			}
			else if(keys_released & KEY_L)
			{
				key_L = 0;
			}
			else if(keysdown & KEY_A)
			{
				if(page_num==NOR_list){
	      	if(MENU_line==0){//boot to NOR.page
						break;
					}
					else if(MENU_line==1){
						//delete lastest geme
						if(show_offset+file_select+1 == game_total_NOR){
							Block_Erase(gl_norOffset-pNorFS[show_offset+file_select].filesize);
						}
						else{
														ui_toast(gl_lastest_game, UI_BAD);	
							wait_btn();
						}
						page_num = NOR_list;
						goto refind_file;
					}
					else{ //MENU_line==2
						//format all
						FormatNor();
						page_num = NOR_list;
						goto refind_file;				
					}
				}
				else{//page_num==SD_list
					if(MENU_line==5){
						//open cht file
						Open_cht_file(pfilename,havecht);	
						re_menu=1;
						MENU_line=1;
						goto re_show_menu;	
					}
					else if(MENU_line==4){
						// do nothing
					}
					else{ //boot
						break;
					}
				}
			}
			ShowTime(page_num,page_mode);
		}	//3

				ui_loading(pfilename, gl_Loading);
		ui_cur_page = 0xFF;

		u32 gamefilesize=0;
		u32 savefilesize=0;		
		u32 ret;

		TCHAR savfilename[100];		
		BYTE saveMODE;
		u32 have_pat=0;
		
		init_FAT_table();		
		if(page_num==SD_list){	//Load to PSRAM or NOR 

			f_chdir(currentpath);//return to game folder	
			res = f_open(&gfile, pfilename, FA_READ);
			if(res == FR_OK)
			{
				f_lseek(&gfile, 0xAC);
				f_read(&gfile, GAMECODE, 4, (UINT *)&ret);
				
				gamefilesize = f_size(&gfile);
				f_close(&gfile);
			}
			else
			{
				memset(GAMECODE,'F',4);
			}	
			
			if(gamefilesize > 0x2000000){
				ShowbootProgress(gl_file_overflow);	
				wait_btn();
				goto refind_file;	
			}
			
			if(MENU_line<2) //PSRAM DirectPSRAM or soft reset   or run NOR game 
			{
				res = Check_game_save_FAT(pfilename,1);//game FAT
				if(res == 0xffffffff){
					error_num = 1;
					Show_error_num(error_num);
					goto re_showfile;
				}
			}								
		}
		else //run nor game 
		{
			pfilename = pNorFS[show_offset+file_select].filename;
			gamefilesize = pNorFS[show_offset+file_select].filesize;
			memcpy(GAMECODE,&pNorFS[show_offset+file_select].gamename[0xC],4);
		}
		
		ShowbootProgress(gl_check_sav);				
		memcpy(savfilename,pfilename,100);
		u32 strlen8 = strlen(savfilename) ;
		if(is_EMU){
			if(is_EMU ==2){//gb
				(savfilename)[strlen8-2] = 'e';
				(savfilename)[strlen8-1] = 's';
				(savfilename)[strlen8-0] = 'v';		
				(savfilename)[strlen8+1] = 0;	
			}		
			else{
				(savfilename)[strlen8-3] = 'e';
				(savfilename)[strlen8-2] = 's';
				(savfilename)[strlen8-1] = 'v';
			}	
		}
		else{//gba		
			(savfilename)[strlen8-3] = 's';
			(savfilename)[strlen8-2] = 'a';
			(savfilename)[strlen8-1] = 'v';
		}
		#ifdef DEBUG
			//DEBUG_printf("sav %s",savfilename);			
		#endif
		if(is_EMU ==0){//gba
			if(old_Save_num != Save_num){
				Make_mde_file(pfilename,Save_num);
			}
		}	
				
		res = f_mkdir("/SAVER");
		res=f_chdir("/SAVER");
		if(res != FR_OK){
			error_num = 2;
			Show_error_num(error_num);
			goto re_showfile;;
		}


		if(page_num==SD_list){	
			if(MENU_line<2){//PSRAM DirectPSRAM or soft reset
				Make_recently_play_file(currentpath,pfilename);	
			}
		}	

		if(Save_num==0)//auto
		{
			saveMODE = Check_saveMODE(GAMECODE);
		}
		else 
		{
			switch(Save_num)
			{
				case 0x1:saveMODE=0x11;break;//SRAM
				case 0x2:
					if(gamefilesize> 0x1200000){//some eeprom modify rom 
						saveMODE=0x23;//32M //EEPROM8K
					}
					else{ 
						saveMODE=0x22;//EEPROM8K
					}
					break;
				case 0x3:saveMODE=0x21;break;//EEPROM512
				case 0x4:saveMODE=0x32;break;//FLASH64
				case 0x5:saveMODE=0x31;break;//FLASH128
				case 0xf:saveMODE=0x10;break;	
				default:saveMODE=0x00;break;					
			}
		}

		switch(saveMODE)
		{
			case 0x00:savefilesize=0x0;break;//no save
			case 0x11:savefilesize=0x8000;break;//SRAM_TYPE 32k
			case 0x21:savefilesize=0x200;break;//EEPROM_TYPE 512
			case 0x22:savefilesize=0x2000;break;//EEPROM_TYPE 8k	
			case 0x23:savefilesize=0x2000;break;//EEPROM_TYPE v125 v126 must use 8k
			case 0x32:savefilesize=0x10000;break;//FLASH_TYPE 64k
			case 0x33:savefilesize=0x10000;break;//FLASH512_TYPE 64k	
			case 0x31:savefilesize=0x20000;break;//FLASH1M_TYPE 128k
			case 0x10:savefilesize=0x10000;break;//EMU 64k	
			default:	savefilesize=0x10000;break;//UNKNOW,FF  for homebrew SRAM_TYPE	//2018-4-23 some emu homebrew need 64kByte	
		}		
		
		res = f_open(&gfile,savfilename, FA_OPEN_EXISTING);
		
		if(res == FR_OK)//have a old save file
		{
			savefilesize = f_size(&gfile);		
			f_close(&gfile);				
		}					
		else //make a new one
		{	
			//new_save:
			ShowbootProgress(gl_make_sav);
			res = SavefileWrite(savfilename, savefilesize);
			if(res == 0)
			{
				error_num = 5;
				Show_error_num(error_num);
				goto re_showfile;
			}
		}
		#ifdef DEBUG
			//DEBUG_printf("saveMODE %x",saveMODE);
			//DEBUG_printf("savefilesize %x",savefilesize);
		#endif	
		if(MENU_line<2)//PSRAM DirectPSRAM or soft reset   or run NOR game 
		{
			if(savefilesize)
			{
				res = Check_game_save_FAT(savfilename,2);//save FAT
				if(res == 0xffffffff)//   save file error
				{
					error_num = 4;
					Show_error_num(error_num);
					goto re_showfile;
				}
				if(FAT_table_buffer[(FAT_table_SAV_offset+4)/4] == 0)//save fat
				{
					error_num = 3;
					Show_error_num(error_num);
					goto re_showfile;
				}			
				
				Bank_Switching(0);
				res = Loadsavefile(savfilename);							
			}					

			FAT_table_buffer[0x1F0/4] = gamefilesize;//size
			FAT_table_buffer[0x1F4/4] = 0x1;  //rom copy to psram
			FAT_table_buffer[0x1F8/4] = (&EZcardFs)->csize;//0x40;  //secort of cluster
			FAT_table_buffer[0x1FC/4] = (saveMODE<<24) | savefilesize;  //save mode and save file size
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[0],FAT_table_buffer[1]);
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[2],FAT_table_buffer[3]);
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[4],FAT_table_buffer[5]);
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[0x200/4],FAT_table_buffer[0x204/4]);		
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[0x208/4],FAT_table_buffer[0x20C/4]);
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[0x1F0/4],FAT_table_buffer[0x1F4/4]);
			//DEBUG_printf(" %08X %08X ", FAT_table_buffer[0x1F8/4],FAT_table_buffer[0x1FC/4]);					
		}
		
		if(is_EMU)
		{			
			ShowbootProgress(gl_loading_game);	
			f_chdir(currentpath);//return to game folder
			
		  FAT_table_buffer[0x1F4/4] = 0x2;  	//copy mode
			Send_FATbuffer(FAT_table_buffer,1); //only save FAT
								
  		res=LoadEMU2PSRAM(pfilename,is_EMU);
  		SetRompageWithHardReset(0x200,key_L);
  		while(1);
		}
			
		if(page_num==NOR_list){//boot nor game
			
			if(pNorFS[show_offset+file_select].have_patch && pNorFS[show_offset+file_select].have_RTS)
			{	
				ShowbootProgress(gl_check_RTS);		
				u32 size = Check_RTS(pfilename);
				if(size ==0)
				{
					error_num = 6;
					Show_error_num(error_num);
					goto re_showfile;
				}
			}
					
			FAT_table_buffer[0x1F4/4] = 0x2;  //copy mode
			Send_FATbuffer(FAT_table_buffer,1); //only save FAT
			//wait_btn();
			SetRompageWithHardReset(pNorFS[show_offset+file_select].rompage,key_L);
			while(1);
		}
		else {			
	  	switch(MENU_line){
	  		case 0://DirectPSRAM CLEAN BOOT
	  			ShowbootProgress(gl_loading_game);
					Send_FATbuffer(FAT_table_buffer,0);
					GBApatch_Cleanrom(PSRAMBase_S98,gamefilesize);
					//wait_btn();
					SetRompageWithHardReset(0x200,key_L);
		  		break;
		    case 1://PSRAM BOOT WITH ADDON
		    	gl_reset_on = Read_SET_info(1);
					gl_rts_on = Read_SET_info(2);
					gl_sleep_on = Read_SET_info(3);
					gl_cheat_on = Read_SET_info(4);
					
					if(gl_rts_on==1)
					{		
						ShowbootProgress(gl_check_RTS);		
						u32 size = Check_RTS(pfilename);
						if(size ==0)
						{
							error_num = 6;
							Show_error_num(error_num);
							goto re_showfile;
						}
					}		
						
					ShowbootProgress(gl_check_pat);						
					have_pat = Check_pat(pfilename);	
								
					f_chdir(currentpath);//return to game folder	
					ShowbootProgress(gl_loading_game);
					u32 make_pat=0;
					if(have_pat==1)
					{			    		
			    		Send_FATbuffer(FAT_table_buffer,0);//Loading rom	
					}	
					else //(have_pat==0)
					{
						//get the location of the patch
						res = f_open(&gfile,pfilename, FA_READ);	
						f_lseek(&gfile, (gamefilesize-1)&0xFFFE0000);
						f_read(&gfile, pReadCache, 0x20000, &ret);
						f_close(&gfile);
						SetTrimSize(pReadCache,gamefilesize,0x20000,0x0,saveMODE);						
						
						if((gl_engine_sel==0) || (gl_select_lang == 0xE2E2))
						{			
							get_find:	
			    		FAT_table_buffer[0x1F4/4] = 0x2;  // copy mode
							Send_FATbuffer(FAT_table_buffer,1); //only save FAT													
			    		res=Loadfile2PSRAM(pfilename);
			    		make_pat = 1;
						}
						else 
						{
			    		res=use_internal_engine(GAMECODE);	
			    		if(res == 1) 
			    		{
			    			Send_FATbuffer(FAT_table_buffer,0);//Loading rom	
			    		}
			    		else
			    		{
			    			goto get_find;
			    		}
						}
					}									
		    	
		    	if((gl_reset_on==1) || (gl_rts_on==1) || (gl_sleep_on==1) || (gl_cheat_on==1))		    	
		    	{
		    		Patch_SpecialROM_sleepmode();//
		    		GBApatch_PSRAM(PSRAMBase_S98,gamefilesize);		    		
		    	}
		    	//
		    	if(make_pat==1)
		    	{
						ShowbootProgress(gl_make_pat);
						Make_pat_file(pfilename);
					}
					//wait_btn();	
		    	SetRompageWithHardReset(0x200,key_L);
		    	break;
		    case 2://WRITE TO NOR CLEAN    	
		    	f_chdir(currentpath);//return to game folder
					res = Loadfile2NOR(pfilename, gl_norOffset,0x0);
					if(res==0)
					{
						page_num = NOR_list;
						goto refind_file;
					}
					else if(res==2)
					{
						ui_toast("NOR is full", UI_BAD);
						wait_btn();	
						goto refind_file;
					}
		    	break;
		    case 3://WRITE TO NOR ADDON
		    	gl_reset_on = Read_SET_info(1);
					gl_rts_on = Read_SET_info(2);
					gl_sleep_on = Read_SET_info(3);
					gl_cheat_on = Read_SET_info(4);
															
					f_chdir(currentpath);//return to game folder	
					u32 needpatch = 0;
					if((gl_reset_on==1) || (gl_rts_on==1) || (gl_sleep_on==1) || (gl_cheat_on==1))		    	
		    	{
		    		Patch_SpecialROM_sleepmode();//
	      				
						//get the location of the patch
						res = f_open(&gfile,pfilename, FA_READ);	
						if(res==FR_OK){
							f_lseek(&gfile, (gamefilesize-1)&0xFFFE0000);
							f_read(&gfile, pReadCache, 0x20000, &ret);
							f_close(&gfile);
							SetTrimSize(pReadCache,gamefilesize,0x20000,0x1,saveMODE);
						}
						needpatch = 1;
					}
					res = Loadfile2NOR(pfilename, gl_norOffset,needpatch);
					//wait_btn();	
					if(res==0)
					{
						page_num = NOR_list;
						goto refind_file;
					}	
					else if(res==2)
					{
				    //ClearWithBG((u16*)gImage_SD,0, 160-15, 60, 13, 1);
						ui_toast("NOR is full", UI_BAD);
						wait_btn();	
						goto refind_file;
					}		
		    	break;
		    default:
		    	break;
		  }
		}
	}
}
//---------------------------------------------------------------