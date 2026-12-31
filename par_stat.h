/*
#include <linux/types.h>
#include <linux/bitmap.h>
struct ssd; 
struct nand_cmd;

void par_record_nand(struct par_stat *ps, struct ssd *ssd, struct nand_cmd *ncmd, u64 now);
*/
#ifndef _NVMEV_PAR_STAT_H
#define _NVMEV_PAR_STAT_H

#include <linux/types.h>
#include <linux/bitmap.h>

#define PAR_MAX_NS    2
#define PAR_MAX_LUNS  64
#define PAR_MAX_ZONES 1024
#define PAR_ZWIN      256

struct ssd;
struct nand_cmd;

struct par_stat {
	u64 cmds[3];                       /* read / write / erase */
	u64 samples, busy_dies_sum, busy_chs_sum;
	u32 max_busy_dies, nr_luns;
	u64 hist[PAR_MAX_LUNS + 1];        /* #busy dies -> count */
	u64 die_cmds[PAR_MAX_LUNS];
	u64 zone_writes[PAR_MAX_ZONES];
	DECLARE_BITMAP(win_bm, PAR_MAX_ZONES);
	u32 win_cnt, max_zones_win;
	u64 win_zone_sum, win_samples;
};

extern struct par_stat g_par[PAR_MAX_NS];

void par_record_nand(struct par_stat *ps, struct ssd *ssd, struct nand_cmd *ncmd, u64 now);
void par_record_zone(struct par_stat *ps, u32 zid);
int  par_proc_init(void);
void par_proc_exit(void);

#endif

