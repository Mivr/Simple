#!/usr/bin/env bash
# usage: tools/santime.sh [--enforce] <san tree output> [report file]
#
# Runs every sanitizer test binary of a whole-tree san build alone, one after the other, and times each test in it
# (P764). ctest forks one child per test and writes the result lines in run order, so the n-th child of the runner is the
# n-th result line. Each test is timed by wall clock and by the user and system CPU time of its process, printed apart:
# system time swings with the load of the host, user time hardly does, so the bound is on user time, and on wall time
# only while the host is calm (one-minute load below the number of cores). A test is listed when it passes 2 s and over
# the limit when it passes 3 s: 30% of ctest's fixed 10 s limit, so every test keeps three times its time as headroom.
# The tree output is the `--show-full-output` listing of `buck2 build //... --target-platforms toolchains//:linux_san`;
# each `__<name>_results__/results.jsonl` names its binary `__<name>__/<name>`. The report file holds every listed test;
# the summary line counts them. Without --enforce the check only reports and exits 0 (until P765 brings every test under
# 2 s); with it, it exits 1 when a binary is missing or did not run or a test is over the limit, and 2 on a usage error.
set -u
enforce=0
if [ "${1:-}" = "--enforce" ]; then enforce=1; shift; fi
out="${1:?usage: santime.sh [--enforce] <san tree output> [report file]}"
report="${2:-$out.santime}"
[ -f "$out" ] || { echo "santime: no tree output $out"; exit 2; }
root="$(cd "$(dirname "$0")/.." && pwd)"
work="${TMPDIR:?santime: TMPDIR must be set}/santime.$$"
mkdir -p "$work" || exit 2
trap 'rm -rf "$work"' EXIT
cd "$root" || exit 2
export ASAN_OPTIONS="halt_on_error=1:abort_on_error=0:detect_leaks=1:handle_abort=1:handle_sigill=1:handle_sigbus=1:handle_sigfpe=1"
export UBSAN_OPTIONS="halt_on_error=1:abort_on_error=0:print_stacktrace=1"
perl -e '
use strict;
use warnings;
use POSIX ":sys_wait_h";
use Time::HiRes qw(time sleep);

my ($out, $report, $work, $enforce) = @ARGV;
my $limit_s = 3;
my $near_s = 2;
my @near;
my $poll_s = 0.002;
my $ticks = 100;
my $cores = 0;
open(my $info, "<", "/proc/cpuinfo") or die "santime: /proc/cpuinfo: $!\n";
while (<$info>) { $cores++ if /^processor\s*:/ }
close $info;

sub load_now {
    open(my $fh, "<", "/proc/loadavg") or return 1e9;
    my ($one) = split(" ", scalar <$fh>);
    return $one;
}

sub cpu_of {
    my ($pid) = @_;
    open(my $fh, "<", "/proc/$pid/stat") or return undef;
    my $line = <$fh>;
    return undef unless defined $line;
    $line =~ s/^.*\) //;
    my @fields = split(" ", $line);
    return [$fields[11] / $ticks, $fields[12] / $ticks];
}

sub children_of {
    my ($pid) = @_;
    open(my $fh, "<", "/proc/$pid/task/$pid/children") or return ();
    my $line = <$fh> // "";
    return split(" ", $line);
}

sub watch {
    my ($pid) = @_;
    my (%first, %last, %cpu, @order);
    while (waitpid($pid, WNOHANG) == 0) {
        my $now = time;
        for my $child (children_of($pid)) {
            push @order, $child unless exists $first{$child};
            $first{$child} //= $now;
            $last{$child} = $now;
            my $spent = cpu_of($child);
            $cpu{$child} = $spent if defined $spent;
        }
        sleep $poll_s;
    }
    my $status = $?;
    return ($status, [map { [$last{$_} - $first{$_}, @{$cpu{$_} // [0, 0]}] } @order]);
}

sub run_binary {
    my ($binary, $results) = @_;
    my $pid = fork() // die "santime: fork: $!\n";
    if ($pid == 0) {
        open(STDOUT, ">", "/dev/null");
        open(STDERR, ">", "/dev/null");
        exec($binary, "--seed", "1", "--out", $results, "--san-log", "$work/sanlog", "--san-report", "$work/san.txt");
        exit 127;
    }
    return watch($pid);
}

sub result_ids {
    my ($results) = @_;
    my @ids;
    open(my $fh, "<", $results) or return ();
    while (my $row = <$fh>) {
        next if $row =~ /"summary"\s*:/;
        my ($id) = $row =~ /"id"\s*:\s*"([^"]*)"/;
        push @ids, $id if defined $id;
    }
    return @ids;
}

sub judge {
    my ($binary, $times, $ids, $calm) = @_;
    my @over;
    pop @$times if @$times == @$ids + 1;
    my $named = @$times == @$ids;
    for my $index (0 .. $#$times) {
        my ($wall, $user, $system) = @{$times->[$index]};
        my $name = $named ? $ids->[$index] : "$binary test " . ($index + 1) . " of " . scalar(@$ids) . " (unnamed: children seen " . scalar(@$times) . ")";
        my $timed = sprintf("%s wall %.2f s user %.2f s sys %.2f s", $name, $wall, $user, $system);
        push @near, $timed if $user > $near_s || ($calm && $wall > $near_s);
        push @over, $timed if $user > $limit_s || ($calm && $wall > $limit_s);
    }
    return @over;
}

my ($binaries, $missing, @over) = (0, 0);
my $calm_runs = 0;
open(my $list, "<", $out) or die "santime: $out: $!\n";
my %seen;
while (my $line = <$list>) {
    my ($target, $path) = split(" ", $line, 2);
    next unless defined $path && $target =~ /_results$/;
    $path =~ s/\s+$//;
    next unless $path =~ m{^(.*)/__([^/]+)_results__/results\.jsonl$};
    my $binary = "$1/__$2__/$2";
    next if $seen{$binary}++;
    if (!-x $binary) { $missing++; push @over, "$binary missing"; next; }
    $binaries++;
    my $calm = load_now() < $cores;
    $calm_runs++ if $calm;
    my $results = "$work/results.jsonl";
    unlink $results;
    my ($status, $times) = run_binary($binary, $results);
    my $code = $status >> 8;
    if ($code != 0 && $code != 1) { push @over, "$binary did not run (status $code)"; next; }
    push @over, judge($binary, $times, [result_ids($results)], $calm);
}
open(my $fh, ">", $report) or die "santime: $report: $!\n";
print $fh "over: $_\n" for @over;
print $fh "near: $_\n" for @near;
my $verdict = !$enforce ? "REPORT" : ($binaries > 0 && !@over) ? "PASS" : "FAIL";
print "santime $verdict: binaries $binaries (wall judged on $calm_runs, cores $cores), missing $missing, over ${limit_s} s ", scalar(@over), ", over ${near_s} s ", scalar(@near), "\n";
print "   $_\n" for @over[0 .. ($#over < 19 ? $#over : 19)];
exit($verdict eq "FAIL" ? 1 : 0);
' "$out" "$report" "$work" "$enforce"
