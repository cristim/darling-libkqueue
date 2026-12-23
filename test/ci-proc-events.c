// CFLAGS:
// NOTE_EXIT, NOTE_FORK and NOTE_EXEC of short-lived children, with the filter modified while events arrive.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/event.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void)
{
	int bad = 0;
	setvbuf(stdout, NULL, _IONBF, 0);
	for (int round = 0; round < 60; round++) {
		int kq = kqueue(), go[2], status;
		pipe(go);
		pid_t pid = fork();
		if (pid == 0) {
			char c;
			read(go[0], &c, 1);
			if (fork() == 0) _exit(0);
			wait(NULL);
			_exit(7);
		}
		struct kevent k, e;
		EV_SET(&k, pid, EVFILT_PROC, EV_ADD, NOTE_EXIT | NOTE_FORK, 0, NULL);
		if (kevent(kq, &k, 1, NULL, 0, NULL) != 0) { printf("add: %s\n", strerror(errno)); return 1; }
		write(go[1], "x", 1);
		int modify = 0;
		for (int i = 0; i < 20; i++) { // races with the fork and the exit
			EV_SET(&k, pid, EVFILT_PROC, EV_ADD, NOTE_EXIT | NOTE_FORK, 0, (void *)(long)i);
			if (kevent(kq, &k, 1, NULL, 0, NULL) != 0 && errno != ESRCH) modify = errno;
		}
		unsigned got = 0;
		struct timespec t = {3, 0};
		while (!(got & NOTE_EXIT) && kevent(kq, NULL, 0, &e, 1, &t) == 1) got |= e.fflags;
		waitpid(pid, &status, 0);
		if (modify || !(got & NOTE_EXIT)) { printf("round %d: modify error %d, events %#x\n", round, modify, got); bad++; }
		close(kq); close(go[0]); close(go[1]);
	}
	printf("%s: %d of 60 rounds wrong\n", bad ? "FAIL" : "PASS", bad);
	return bad != 0;
}
