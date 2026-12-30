# gdb in batch mode around pluginval (validators-debug.yml): every thread's stack when the plugin is unloaded, when
# the program exits, and when a signal stops it (SIGSEGV, SIGPIPE).
set pagination off
set confirm off
set print thread-events off
handle SIGUSR1 nostop noprint pass
handle SIGUSR2 nostop noprint pass
handle SIG32 nostop noprint pass
handle SIG33 nostop noprint pass
handle SIGPIPE stop print nopass
set breakpoint pending on

# The plugin's library closed: which threads still run, and where.
break dlclose
commands
  silent
  printf "=== dlclose: the threads alive ===\n"
  info threads
  thread apply all bt 12
  continue
end

# The program ends: which threads still run (a thread of the plugin's still alive here dies with its code unmapped).
# (-qualified: the C library's exit alone, not every method called exit, as juce::CriticalSection's)
break -qualified exit
commands
  silent
  printf "=== exit: the threads alive ===\n"
  info threads
  thread apply all bt 12
  continue
end

run
printf "=== pluginval stopped ===\n"
info threads
printf "=== the stopping thread ===\n"
bt 60
printf "=== every thread ===\n"
thread apply all bt 30
