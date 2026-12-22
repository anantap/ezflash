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
#include "browse.h"
#include "rts_layout.h"

// The stock pictures (pages, icons, splash, manuals) are gone: the new menu
// draws its own. draw.c keeps a stand-in for the five pages the code still names.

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
u8 gl_power_on;
u16 gl_resume;			// SELECT in the browser: load the save state once the game runs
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
	scanKeys();                  // libgba keeps presses until read: start from now
	keysDown(); keysUp();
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
// The new menu: browse.c (the slide rule) and settings.c draw everything.
static u32 ui_cur_page = 0xFF;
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
// Both sorted by name with qsort: the stock bubble sort took seconds on a
// folder of a few hundred games (n*n/2 compares, three DMA copies a swap).
// Names in one folder differ, so the order is the same as before.
static int by_folder_name(const void *a, const void *b)
{
	return strcmp((const char *)((const FM_Folder_FS *)a)->filename, (const char *)((const FM_Folder_FS *)b)->filename);
}
static int by_file_name(const void *a, const void *b)
{
	return strcmp((const char *)((const FM_FILE_FS *)a)->filename, (const char *)((const FM_FILE_FS *)b)->filename);
}
void Sort_folder(u32 folder_total)
{
	if (folder_total > 1) qsort(pFolder, folder_total, sizeof(FM_Folder_FS), by_folder_name);
}
//---------------------------------------------------------------------------------
//Sort file 
void Sort_file(u32 game_total_SD)
{
	if (game_total_SD > 1) qsort(pFilename_buffer, game_total_SD, sizeof(FM_FILE_FS), by_file_name);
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
	// before anything puts its stack this low
	gl_power_on = *(vu32 *)QUIT_MARK_AT != QUIT_MARK;
	*(vu32 *)QUIT_MARK_AT = 0;

	irqInit();
	irqEnable(IRQ_VBLANK);

	REG_IME = 1;

	u32 res;
	u32 file_select;
	u32 show_offset;
	PAGE_NUM page_num=SD_list;
	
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

	u32 key_L = 0;
	u32 play_re = 0xBB;
refind_file:
	browse_reload();                 // read the card again
	while (1) {                       // each pass: choose a game, start it
re_showfile:
	page_num = SD_list;
	file_select = 0;
	show_offset = 0;
	play_re = 0xBB;
	ui_loading_addons = 0;

	BrowsePick pick;
	browse(currentpath, &pick);       // the slide rule, until a game is chosen
	key_L = pick.keyL;
	gl_resume = 0;

	TCHAR *pfilename;
	if (!pick.recent) {
		f_chdir(currentpath);
		pfilename = pFilename_buffer[pick.index].filename;
	}
	else {
		play_re = pick.index;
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

	u8 Save_num=0;//save type: auto, unless the game has a .mde file
	u8 old_Save_num=0;
	u32 havecht = 0;
	u32 MENU_line;
	u32 is_EMU=Check_file_type(pfilename);
	if(is_EMU == 0xff)
	{
		goto re_showfile;
	}
	else if(is_EMU)
	{
		Save_num = 0xF;
	}
	else{
		res=f_chdir(currentpath);
		old_Save_num = Check_mde_file(pfilename);
		Save_num	= old_Save_num;
	}
	(void)havecht;

	// A starts with the add-ons switched on in Settings (MENU_line 1, the stock
	// "boot with add-on"); with none on, or with SELECT + A, it starts clean (0).
	CheckSwitch();
	static char addons[64];
	addons[0] = 0;
	if (!is_EMU && !pick.clean) {
		if (gl_reset_on == 1) strcat(addons, "Quit to menu, ");
		if (gl_rts_on == 1) strcat(addons, "Save state, ");
		if (gl_sleep_on == 1) strcat(addons, "Sleep, ");
	}
	MENU_line = addons[0] ? 1 : 0;
	if (addons[0]) addons[strlen(addons) - 2] = 0;
	else strcpy(addons, pick.clean ? "No add-ons, this time" : "No add-ons");
	gl_resume = pick.resume && !is_EMU && gl_rts_on == 1;
	ui_loading_addons = gl_resume ? "From its save state" : addons;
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
						SetRampage(0xA0);
						// as GBApatch_PSRAM picks between the menu and the quick keys
						rts_layout((vu8*)SRAMSaver, gl_reset_on==1 || gl_sleep_on==1 || gl_cheat_on==1);
						SetRampage(0x0);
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