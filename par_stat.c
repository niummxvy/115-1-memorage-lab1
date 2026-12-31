#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include "nvmev.h"
#include "ssd.h"
#include "par_stat.h"

struct par_stat g_par[PAR_MAX_NS];
static struct proc_dir_entry *par_proc;
static const char *ns_name[PAR_MAX_NS] = { "conv", "zns" };

void par_record_nand(struct par_stat *ps, struct ssd *ssd, struct nand_cmd *ncmd, u64 now)
{
	struct ssdparams *spp = &ssd->sp;
	int c, l, busy = 0, busy_ch = 0, idx;

	if (!ps || !ncmd || !ncmd->ppa)
		return;

	switch (ncmd->cmd) {
	case NAND_READ:  ps->cmds[0]++; break;
	case NAND_WRITE: ps->cmds[1]++; break;
	case NAND_ERASE: ps->cmds[2]++; break;
	default: return;
	}

	for (c = 0; c < spp->nchs; c++) {
		int chb = 0;
		for (l = 0; l < spp->luns_per_ch; l++) {
			if (ssd->ch[c].lun[l].next_lun_avail_time > now) {
				busy++;
				chb = 1;
			}
		}
		busy_ch += chb;
	}

	ps->nr_luns = min_t(u32, spp->tt_luns, PAR_MAX_LUNS);
	idx = ncmd->ppa->g.ch * spp->luns_per_ch + ncmd->ppa->g.lun;
	if (idx >= 0 && idx < PAR_MAX_LUNS)
		ps->die_cmds[idx]++;

	if (busy > PAR_MAX_LUNS)
		busy = PAR_MAX_LUNS;
	ps->hist[busy]++;
	ps->samples++;
	ps->busy_dies_sum += busy;
	ps->busy_chs_sum += busy_ch;
	if (busy > ps->max_busy_dies)
		ps->max_busy_dies = busy;

	if ((ps->samples & 0x3FF) == 0)
		pr_info("NVMeVirt[par] %s: samples=%llu avg_busy_dies=%llu.%02llu max=%u\n",
			ps == &g_par[0] ? "conv" : "zns", ps->samples,
			ps->busy_dies_sum / ps->samples,
			(ps->busy_dies_sum * 100 / ps->samples) % 100,
			ps->max_busy_dies);
}

void par_record_zone(struct par_stat *ps, u32 zid)
{
	u32 n;

	if (!ps || zid >= PAR_MAX_ZONES)
		return;
	ps->zone_writes[zid]++;
	__set_bit(zid, ps->win_bm);
	if (++ps->win_cnt < PAR_ZWIN)
		return;
	n = bitmap_weight(ps->win_bm, PAR_MAX_ZONES);
	ps->win_zone_sum += n;
	ps->win_samples++;
	if (n > ps->max_zones_win)
		ps->max_zones_win = n;
	bitmap_zero(ps->win_bm, PAR_MAX_ZONES);
	ps->win_cnt = 0;
}

static int par_show(struct seq_file *m, void *v)
{
	int n, i, touched;

	for (n = 0; n < PAR_MAX_NS; n++) {
		struct par_stat *ps = &g_par[n];
		u64 s = ps->samples ? ps->samples : 1;
		u64 w = ps->win_samples ? ps->win_samples : 1;

		seq_printf(m, "[%s] R=%llu W=%llu E=%llu\n", ns_name[n],
			   ps->cmds[0], ps->cmds[1], ps->cmds[2]);
		seq_printf(m, "  avg_busy_dies=%llu.%02llu avg_busy_chs=%llu.%02llu max_busy_dies=%u\n",
			   ps->busy_dies_sum / s, (ps->busy_dies_sum * 100 / s) % 100,
			   ps->busy_chs_sum / s, (ps->busy_chs_sum * 100 / s) % 100,
			   ps->max_busy_dies);
		seq_puts(m, "  die_cmds:");
		for (i = 0; i < ps->nr_luns; i++)
			seq_printf(m, " %llu", ps->die_cmds[i]);
		seq_puts(m, "\n  hist_busy_dies:");
		for (i = 1; i <= ps->nr_luns; i++)
			seq_printf(m, " %d:%llu", i, ps->hist[i]);
		for (i = 0, touched = 0; i < PAR_MAX_ZONES; i++)
			touched += !!ps->zone_writes[i];
		seq_printf(m, "\n  zones_touched=%d avg_zones_per_win=%llu.%02llu max_zones_per_win=%u\n",
			   touched, ps->win_zone_sum / w, (ps->win_zone_sum * 100 / w) % 100,
			   ps->max_zones_win);
	}
	return 0;
}

static int par_open(struct inode *inode, struct file *file)
{
	return single_open(file, par_show, NULL);
}

static ssize_t par_write(struct file *f, const char __user *b, size_t len, loff_t *off)
{
	int n;
	for (n = 0; n < PAR_MAX_NS; n++) {
		struct par_stat *ps = &g_par[n];
		u64 s = ps->samples ? ps->samples : 1;
		if (!ps->samples) continue;
		pr_info("NVMeVirt[par] %s: R=%llu W=%llu E=%llu avg_busy_dies=%llu.%02llu "
			"avg_busy_chs=%llu.%02llu max_busy_dies=%u\n",
			ns_name[n], ps->cmds[0], ps->cmds[1], ps->cmds[2],
			ps->busy_dies_sum / s, (ps->busy_dies_sum * 100 / s) % 100,
			ps->busy_chs_sum / s, (ps->busy_chs_sum * 100 / s) % 100,
			ps->max_busy_dies);
	}
	memset(g_par, 0, sizeof(g_par));
	pr_info("NVMeVirt[par] stats reset\n");
	return len;
}


static const struct proc_ops par_fops = {
	.proc_open    = par_open,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
	.proc_write   = par_write,
};

int par_proc_init(void)
{
	par_proc = proc_create("nvmev_par", 0666, NULL, &par_fops);
	return par_proc ? 0 : -ENOMEM;
}

void par_proc_exit(void)
{
	if (par_proc)
		proc_remove(par_proc);
}
