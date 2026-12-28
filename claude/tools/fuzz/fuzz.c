// Coverage-guided mutation fuzzer for the disk image readers (GCC trace-pc).
//  fuzz MODE SECONDS SEED...   fuzz, saving one input per distinct failure
//  fuzz -r MODE FILE           replay one input (leak check runs at exit)
//  fuzz -g                     write woz seeds
#define _GNU_SOURCE		// nftw
#include "defc.h"
#include "input_map.h"
#include <dirent.h>
#include <ftw.h>
#include <grp.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>

#define MAP_SIZE	65536
#define MAX_CORPUS	600
#define FUZZ_MAX	(2048 * 1024)

static byte *g_map;

void __sanitizer_cov_trace_pc(void);

void
__sanitizer_cov_trace_pc(void)
{
	static unsigned long prev;
	unsigned long pc;

	pc = (unsigned long)__builtin_return_address(0);
	if(g_map) {
		g_map[(pc ^ prev) & (MAP_SIZE - 1)]++;
		prev = pc >> 1;
	}
}

typedef struct {
	const char *name, *file;
	int	slot, part_num, blocks;
} Mode;

static const Mode g_modes[] = {
	{ "dsk",  "in.dsk",     6, -1, 0 },
	{ "nib",  "in.nib",     6, -1, 0 },
	{ "woz5", "in.woz",     6, -1, 0 },
	{ "woz3", "in.woz",     5, -1, 0 },
	{ "po",   "in.po",      5, -1, 0 },
	{ "2mg",  "in.2mg",     6, -1, 0 },
	{ "dc",   "in.dc",      5, -1, 0 },
	{ "gz",   "in.dsk.gz",  6, -1, 0 },
	{ "sdk",  "in.sdk",     6, -1, 0 },
	{ "zip",  "in.zip",     7,  0, 0 },
	{ "part", "in.hdv",     7,  1, 0 },
	{ "as",   "dir/x.applesingle", 7, -1, 1600 },
	{ "dynw", "writes",     7, -1, 1600 },
	{ "smpt", "calls",      7, -1, 0 },
	{ "cfg",  "in.cfg",     0, -1, 0 },
	{ "imap", "in.map",     0, -1, 0 },
};

// smpt: the input is a list of guest SmartPort and ProDOS block calls, made
//  against a plain image in s7d1 and a compressed one (held in RAM) in s7d2
#define CALL_SIZE	16	// entry point, command, then its parameters

extern Engine_reg engine;
extern int g_rom_version;

static char g_dir[256], g_path[600], g_mount[600];

// dynw: the input is a list of guest block writes into a shared folder
#define REC_SIZE	514		// le16 block number, then the block
#define NOBODY		65534

static int
remove_one(const char *path, const struct stat *sb, int type, struct FTW *ftw)
{
	(void)sb;
	(void)type;
	return ftw->level ? remove(path) : 0;
}

static void
add_file(const char *name, size_t len)
{
	static byte fill[4096];
	char	path[700];
	int	fd;

	memset(fill, 'a', sizeof(fill));
	snprintf(path, sizeof(path), "%s/%s", g_mount, name);
	fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if(fd < 0 || write(fd, fill, len) != (ssize_t)len ||
			(!geteuid() && fchown(fd, NOBODY, NOBODY))) {
		perror(path);
		exit(1);
	}
	close(fd);
}

// The shared folder sits alone in box/, so anything else appearing there
//  has escaped from it
static void
reset_folder(void)
{
	char	box[600], sub[700];

	snprintf(box, sizeof(box), "%s/box", g_dir);
	mkdir(box, 0755);
	nftw(box, remove_one, 16, FTW_DEPTH | FTW_PHYS);
	snprintf(sub, sizeof(sub), "%s/sub", g_mount);
	mkdir(g_mount, 0755);
	mkdir(sub, 0755);
	add_file("hello.txt", 20);
	add_file("big.bin", 3000);
	add_file("sub/inner.txt", 20);
	if(!geteuid() && (chown(box, NOBODY, NOBODY) ||
			chown(g_mount, NOBODY, NOBODY) ||
			chown(sub, NOBODY, NOBODY))) {
		perror("chown");
		exit(1);
	}
}

static int
escaped(void)
{
	char	box[600];
	struct dirent *ent;
	DIR	*dir;
	int	found = 0;

	snprintf(box, sizeof(box), "%s/box", g_dir);
	dir = opendir(box);
	while(dir && (ent = readdir(dir))) {
		if(strcmp(ent->d_name, ".") && strcmp(ent->d_name, "..") &&
					strcmp(ent->d_name, "dir")) {
			found = 1;
		}
	}
	if(dir) {
		closedir(dir);
	}
	return found;
}

static void
drop_root(void)
{
	if(!geteuid() && (setgid(NOBODY) || setuid(NOBODY))) {
		perror("drop_root");
		exit(1);
	}
}

static void
own(const char *path)
{
	if(!geteuid() && chown(path, NOBODY, NOBODY)) {
		perror(path);
		exit(1);
	}
}

static size_t read_file(const char *path, byte *buf);

static void
run_writes(const Mode *m)
{
	static byte rec[FUZZ_MAX];
	Disk	*dsk;
	size_t	len, pos;
	ssize_t	ret;
	int	fd;

	fd = open(g_path, O_RDONLY);
	ret = (fd < 0) ? 0 : read(fd, rec, sizeof(rec));
	close(fd);
	len = (ret < 0) ? 0 : (size_t)ret;
	insert_disk(m->slot, 0, g_mount, 0, 0, m->part_num, m->blocks);
	dsk = iwm_get_dsk_from_slot_drive(m->slot, 0);
	if(!dsk->dynapro_info_ptr) {
		exit(1);
	}
	for(pos = 0; pos + REC_SIZE <= len; pos += REC_SIZE) {
		dynapro_write(dsk, &rec[pos + 2],
			(dword64)((rec[pos] + 256 * rec[pos + 1]) % m->blocks)
								* 512, 512);
	}
	iwm_eject_disk(dsk);
}

static void
poke(word32 addr, const byte *bptr, int len)
{
	int	i;

	for(i = 0; i < len; i++) {
		set_memory_c(addr + i, bptr[i], 0);
	}
}

static void
run_calls(void)
{
	static byte rec[FUZZ_MAX];
	static const byte image[280 * 512];
	const byte *r;
	struct stat sb;
	char	po[600], gz[600];
	size_t	len, pos;
	ssize_t	ret;
	int	fd;

	fd = open(g_path, O_RDONLY);
	ret = (fd < 0) ? 0 : read(fd, rec, sizeof(rec));
	close(fd);
	len = (ret < 0) ? 0 : (size_t)ret;

	// The plain image is rewritten each run, since calls modify it
	snprintf(po, sizeof(po), "%s/plain.po", g_dir);
	snprintf(gz, sizeof(gz), "%s/packed.2mg.gz", g_dir);
	fd = open(po, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if(write(fd, image, sizeof(image)) != sizeof(image)) {
		exit(1);
	}
	close(fd);
	insert_disk(7, 0, po, 0, 0, -1, 0);
	insert_disk(7, 1, gz, 0, 0, -1, 0);
	if(!iwm_get_dsk_from_slot_drive(7, 1)->raw_data) {
		fprintf(stderr, "compressed image did not mount\n");
		exit(1);
	}

	fixed_memory_ptrs_init();
	g_rom_version = 3;
	memory_ptr_init();
	setup_pageinfo();

	for(pos = 0; pos + CALL_SIZE <= len && pos < 64 * CALL_SIZE;
							pos += CALL_SIZE) {
		r = &rec[pos];
		engine.psr = 0x130;
		engine.direct = 0;
		engine.kpc = 0xc70d;
		if(r[0] & 1) {
			poke(0x42, &r[2], 6);
			do_c70a(0);
		} else {
			// JSR, then the command byte and command list address
			poke(0x1f1, (const byte *)"\xff\x02", 2);
			poke(0x300, &r[1], 1);
			poke(0x301, (const byte *)"\x00\x10\x00", 3);
			poke(0x1000, &r[2], 14);
			engine.stack = 0x1f0;
			do_c70d(0);
		}
	}

	iwm_eject_disk(iwm_get_dsk_from_slot_drive(7, 0));
	iwm_eject_disk(iwm_get_dsk_from_slot_drive(7, 1));
	if(stat(po, &sb) || sb.st_size != 280 * 512) {
		fprintf(stderr, "image changed size\n");
		abort();
	}
}

// Load the settings, save them, then load what was saved
static void
run_cfg(void)
{
	// kegs_init() sets up the memory map before reading the settings
	fixed_memory_ptrs_init();
	setup_pageinfo();
	config_set_config_kegs_name(g_path);
	config_init();
	(void)config_write_config_kegs_file(0);
	config_parse_config_kegs_file();
}

// A saved input map must load back to the same bindings
static void
run_imap(void)
{
	static byte first[FUZZ_MAX], second[FUZZ_MAX];
	char	a[600], b[600];
	size_t	len;

	snprintf(a, sizeof(a), "%s/a.map", g_dir);
	snprintf(b, sizeof(b), "%s/b.map", g_dir);
	unlink(a);
	unlink(b);
	imap_init();
	(void)imap_load_file(g_path);
	if(imap_write_default_file(a)) {
		return;
	}
	imap_init();
	(void)imap_load_file(a);
	if(imap_write_default_file(b)) {
		return;
	}
	len = read_file(a, first);
	if(read_file(b, second) != len || memcmp(first, second, len)) {
		fprintf(stderr, "saved map differs after reload\n");
		abort();
	}
}

static void
run_one(const Mode *m)
{
	Disk	*dsk;
	int	i;

	if(!strcmp(m->name, "cfg")) {
		run_cfg();
		return;
	}
	if(!strcmp(m->name, "imap")) {
		run_imap();
		return;
	}
	if(!strcmp(m->name, "smpt")) {
		run_calls();
		return;
	}
	if(!strcmp(m->name, "dynw")) {
		run_writes(m);
		return;
	}
	insert_disk(m->slot, 0, g_mount, 0, 0, m->part_num, m->blocks);
	dsk = iwm_get_dsk_from_slot_drive(m->slot, 0);
	if(dsk->fd < 0 && !dsk->raw_data && !dsk->dynapro_info_ptr) {
		return;
	}
	if(!dsk->smartport && dsk->trks) {
		// Visit every track, then write it all back
		for(i = 0; i < 160; i++) {
			iwm_move_to_ftrack(dsk, i << 16, 0, 0);
			if(dsk->trks[i].track_bits && !dsk->write_prot) {
				dsk->trks[i].dirty = 1;
				dsk->disk_dirty = 1;
			}
		}
		iwm_flush_disk_to_unix(dsk);
	}
	if(dsk->fd >= 0 || dsk->raw_data || dsk->dynapro_info_ptr) {
		iwm_eject_disk(dsk);
	}
}

static void
write_file(const char *path, const byte *buf, size_t len)
{
	int	fd;

	fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if(fd < 0 || write(fd, buf, len) != (ssize_t)len) {
		perror(path);
		exit(1);
	}
	close(fd);
}

static size_t
read_file(const char *path, byte *buf)
{
	ssize_t	ret;
	int	fd;

	fd = open(path, O_RDONLY);
	if(fd < 0) {
		perror(path);
		exit(1);
	}
	ret = read(fd, buf, FUZZ_MAX);
	close(fd);
	return (ret < 0) ? 0 : (size_t)ret;
}

static word32
rnd(word32 n)
{
	static dword64 s = 0x9e3779b97f4a7c15ULL;

	s ^= s << 13;
	s ^= s >> 7;
	s ^= s << 17;
	return n ? (word32)(s % n) : 0;
}

static size_t
pick_pos(size_t len)
{
	// Headers live at the front, so aim there most of the time
	switch(rnd(4)) {
	case 0: return rnd((word32)MY_MIN(len, 96));
	case 1: return rnd((word32)MY_MIN(len, 2048));
	default: return rnd((word32)len);
	}
}

static size_t
mutate(byte *buf, size_t len)
{
	static const word32 vals[] = { 0, 1, 2, 0x7f, 0x80, 0xff, 0x100, 0x200,
		0x7fff, 0x8000, 0xffff, 0x10000, 0x23000, 0xc8000, 0x7fffffff,
		0x80000000, 0xfffffe00, 0xffffffff };
	size_t	pos, src, n;
	word32	val;
	int	i, j, width, count;

	count = 1 << rnd(5);
	for(i = 0; i < count && len > 8; i++) {
		pos = pick_pos(len);
		switch(rnd(7)) {
		case 0: buf[pos] ^= 1 << rnd(8); break;
		case 1: buf[pos] = (byte)rnd(256); break;
		case 2:
		case 3:
			val = vals[rnd(sizeof(vals) / sizeof(vals[0]))];
			width = 1 << rnd(3);
			j = rnd(2);
			for(n = 0; n < (size_t)width && pos + n < len; n++) {
				buf[pos + n] = (byte)(val >>
					(8 * (j ? n : (width - 1 - n))));
			}
			break;
		case 4:
			src = pick_pos(len);
			n = rnd(64) + 1;
			n = MY_MIN(n, len - MY_MAX(pos, src));
			memmove(&buf[pos], &buf[src], n);
			break;
		case 5:
			if(rnd(8) == 0) {
				len = pos + 1;		// Truncate
			}
			break;
		default:
			buf[pos] += (byte)(rnd(9) - 4);
			break;
		}
	}
	return len;
}

// Seeds are the folder's own directory, index and bitmap blocks: each one
//  alone, then all of them together
static void
write_dynw_seeds(void)
{
	static byte all[64 * REC_SIZE];
	Disk	*dsk;
	char	name[32];
	size_t	len;
	int	block, i, count;

	snprintf(g_dir, sizeof(g_dir), "/dev/shm/fz-seed");
	snprintf(g_mount, sizeof(g_mount), "%s/box/dir", g_dir);
	mkdir(g_dir, 0755);
	reset_folder();
	insert_disk(7, 0, g_mount, 0, 0, -1, 1600);
	dsk = iwm_get_dsk_from_slot_drive(7, 0);
	len = 0;
	count = 0;
	for(block = 2; block < 40; block++) {
		for(i = 0; i < 512 && !dsk->raw_data[block * 512 + i]; i++) {
		}
		if(i == 512 || len >= sizeof(all)) {
			continue;
		}
		all[len] = (byte)block;
		all[len + 1] = 0;
		memcpy(&all[len + 2], &dsk->raw_data[block * 512], 512);
		snprintf(name, sizeof(name), "dynw-%d.seed", count++);
		write_file(name, &all[len], REC_SIZE);
		len += REC_SIZE;
	}
	write_file("dynw-all.seed", all, len);
	printf("dynw: %d block seeds\n", count);
	fflush(stdout);
	iwm_eject_disk(dsk);
}

int
main(int argc, char **argv)
{
	static byte *corpus[MAX_CORPUS], seen[MAP_SIZE], buf[FUZZ_MAX];
	static size_t corpus_len[MAX_CORPUS];
	static char keys[200][300];
	Disk	*dsk;
	const Mode *m;
	const char *mode, *out;
	struct rlimit lim;
	size_t	len;
	time_t	end;
	char	logpath[600], line[400], key[300], name[600];
	FILE	*f;
	dword64	execs;
	pid_t	pid;
	int	ncorpus, nkeys, status, pick, replay, i, novel, fd, dynw, lowpriv;

	woz_crc_init();				// kegs_init() does this
	if(argc == 2 && !strcmp(argv[1], "-g")) {
		// Convert sector images to WOZ so the seeds contain tracks
		iwm_init();
		for(i = 0; i < 2; i++) {
			const char *seed = i ? "woz3.seed" : "woz5.seed";

			len = read_file(i ? "po.seed" : "dsk.seed", buf);
			write_file(seed, buf, len);
			insert_disk(i ? 5 : 6, 0, seed, 0, 0, -1, 0);
			dsk = iwm_get_dsk_from_slot_drive(i ? 5 : 6, 0);
			woz_reparse_woz(dsk);
			write_file(seed,
				((Woz_info *)dsk->wozinfo_ptr)->wozptr,
				((Woz_info *)dsk->wozinfo_ptr)->woz_size);
			printf("%s: %u bytes\n", seed, (word32)
				((Woz_info *)dsk->wozinfo_ptr)->woz_size);
			fflush(stdout);
			iwm_eject_disk(dsk);
		}
		write_dynw_seeds();
		_exit(0);
	}
	replay = !strcmp(argv[1], "-r");
	mode = argv[1 + replay];
	m = 0;
	for(i = 0; i < (int)(sizeof(g_modes) / sizeof(g_modes[0])); i++) {
		if(!strcmp(mode, g_modes[i].name)) {
			m = &g_modes[i];
		}
	}
	if(!m) {
		return 2;
	}
	snprintf(g_dir, sizeof(g_dir), "/dev/shm/fz-%s", mode);
	mkdir(g_dir, 0755);
	snprintf(name, sizeof(name), "%s/dir", g_dir);
	mkdir(name, 0755);
	snprintf(g_path, sizeof(g_path), "%s/%s", g_dir, m->file);
	snprintf(g_mount, sizeof(g_mount), "%s", m->blocks ? name : g_path);
	dynw = !strcmp(mode, "dynw");
	if(dynw) {
		snprintf(g_mount, sizeof(g_mount), "%s/box/dir", g_dir);
	}
	iwm_init();
	lowpriv = dynw || !strcmp(mode, "cfg");
	if(lowpriv && chmod(g_dir, 0777)) {
		perror(g_dir);
		return 1;
	}
	if(!strcmp(mode, "smpt")) {
		// insert_disk() opens the .gz by name, from the work directory
		len = read_file("smpt.2mg.gz", buf);
		snprintf(name, sizeof(name), "%s/packed.2mg.gz", g_dir);
		write_file(name, buf, len);
	}

	if(replay) {
		len = read_file(argv[3], buf);
		write_file(g_path, buf, len);
		if(dynw) {
			reset_folder();
		}
		if(lowpriv) {
			own(g_path);
			drop_root();
		}
		run_one(m);
		if(dynw && escaped()) {
			printf("A file escaped the shared folder\n");
			return 1;
		}
		return 0;
	}

	ncorpus = 0;
	for(i = 3; i < argc && ncorpus < MAX_CORPUS; i++) {
		len = read_file(argv[i], buf);
		corpus[ncorpus] = malloc(len + 1);
		memcpy(corpus[ncorpus], buf, len);
		corpus_len[ncorpus++] = len;
	}
	snprintf(logpath, sizeof(logpath), "%s/log", g_dir);
	out = "crash";
	mkdir(out, 0755);
	g_map = mmap(0, MAP_SIZE, PROT_READ | PROT_WRITE,
					MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	nkeys = 0;
	execs = 0;
	end = time(0) + atoi(argv[2]);
	while(time(0) < end) {
		// Run each seed unmodified first
		pick = (execs < (dword64)(argc - 3)) ? (int)execs :
						(int)rnd((word32)ncorpus);
		len = corpus_len[pick];
		memcpy(buf, corpus[pick], len);
		if(execs >= (dword64)(argc - 3)) {
			len = mutate(buf, len);
			if(!strncmp(mode, "woz", 3) && len > 12) {
				memset(&buf[8], 0, 4);	// CRC 0 is not checked
			}
		}
		execs++;
		write_file(g_path, buf, len);
		if(dynw) {
			reset_folder();
		}
		if(lowpriv) {
			own(g_path);
		}
		memset(g_map, 0, MAP_SIZE);
		pid = fork();
		if(pid == 0) {
			fd = open("/dev/null", O_WRONLY);
			dup2(fd, 1);
			fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
			dup2(fd, 2);
			lim.rlim_cur = lim.rlim_max = 4 * 1024 * 1024;
			setrlimit(RLIMIT_FSIZE, &lim);
			signal(SIGXFSZ, SIG_IGN);
			alarm(10);
			if(lowpriv) {
				drop_root();
			}
			run_one(m);
			_exit(0);
		}
		waitpid(pid, &status, 0);
		if(dynw && escaped()) {
			status = 0x4f00;	// Fail: left the shared folder
		}
		novel = 0;
		for(i = 0; i < MAP_SIZE; i++) {
			// Bucket hit counts so loop depth counts as new
			if(g_map[i]) {
				pick = 0;
				while((g_map[i] >> pick) > 1) {
					pick++;
				}
				if(!(seen[i] & (1 << pick))) {
					seen[i] |= (byte)(1 << pick);
					novel = 1;
				}
			}
		}
		if(WIFEXITED(status) && WEXITSTATUS(status) == 0) {
			if(novel && ncorpus < MAX_CORPUS) {
				corpus[ncorpus] = malloc(len + 1);
				memcpy(corpus[ncorpus], buf, len);
				corpus_len[ncorpus++] = len;
			}
			continue;
		}
		// Key: how it died plus the first location in our sources
		snprintf(key, sizeof(key), "status %x", status);
		f = fopen(logpath, "r");
		while(f && fgets(line, sizeof(line), f)) {
			char *p = strstr(line, "IIGS-Emu/src/");
			if(p) {
				snprintf(key, sizeof(key), "%x %s", status,
								p + 13);
				break;
			}
		}
		if(f) {
			fclose(f);
		}
		key[strcspn(key, "\n")] = 0;
		for(i = 0; i < nkeys && strcmp(keys[i], key); i++) {
		}
		if(i == nkeys && nkeys < 200) {
			strcpy(keys[nkeys++], key);
			snprintf(name, sizeof(name), "%s/%s-%d", out, mode, i);
			write_file(name, buf, len);
			printf("%s: FAIL %d: %s\n", mode, i, key);
			fflush(stdout);
		}
	}
	printf("%s: %llu execs, %d corpus, %d distinct failures\n", mode,
						execs, ncorpus, nkeys);
	return 0;
}
