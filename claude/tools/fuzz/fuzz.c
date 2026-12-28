// Coverage-guided mutation fuzzer for the disk image readers (GCC trace-pc).
//  fuzz MODE SECONDS SEED...   fuzz, saving one input per distinct failure
//  fuzz -r MODE FILE           replay one input (leak check runs at exit)
//  fuzz -g                     write woz seeds
#include "defc.h"
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>

#define MAP_SIZE	65536
#define MAX_CORPUS	600
#define MAX_INPUT	(2048 * 1024)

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
};

static char g_dir[256], g_path[600], g_mount[600];

static void
run_one(const Mode *m)
{
	Disk	*dsk;
	int	i;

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
	ret = read(fd, buf, MAX_INPUT);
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

int
main(int argc, char **argv)
{
	static byte *corpus[MAX_CORPUS], seen[MAP_SIZE], buf[MAX_INPUT];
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
	int	ncorpus, nkeys, status, pick, replay, i, novel, fd;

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
	iwm_init();

	if(replay) {
		len = read_file(argv[3], buf);
		write_file(g_path, buf, len);
		run_one(m);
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
			run_one(m);
			_exit(0);
		}
		waitpid(pid, &status, 0);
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
