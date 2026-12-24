// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! What Speed.h counts, counted the same way: cycles and instructions in user
//! mode, allocations and the bytes they asked for. Linux only.

use std::alloc::{GlobalAlloc, Layout, System};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};

static ALLOCATIONS: AtomicUsize = AtomicUsize::new(0);
static BYTES: AtomicUsize = AtomicUsize::new(0);

struct Counted;

/// A load and a store, not a locked add: the program has one thread.
fn count(size: usize) {
    ALLOCATIONS.store(ALLOCATIONS.load(Relaxed) + 1, Relaxed);
    BYTES.store(BYTES.load(Relaxed) + size, Relaxed);
}

// SAFETY: every call goes to the system's allocator with what it was given.
unsafe impl GlobalAlloc for Counted {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        count(layout.size());
        unsafe { System.alloc(layout) }
    }

    unsafe fn alloc_zeroed(&self, layout: Layout) -> *mut u8 {
        count(layout.size());
        unsafe { System.alloc_zeroed(layout) }
    }

    unsafe fn realloc(&self, pointer: *mut u8, layout: Layout, size: usize) -> *mut u8 {
        count(size);
        unsafe { System.realloc(pointer, layout, size) }
    }

    unsafe fn dealloc(&self, pointer: *mut u8, layout: Layout) {
        unsafe { System.dealloc(pointer, layout) }
    }
}

#[global_allocator]
static ALLOCATOR: Counted = Counted;

/// Allocations and bytes so far.
pub fn allocated() -> (usize, usize) {
    (ALLOCATIONS.load(Relaxed), BYTES.load(Relaxed))
}

/// `perf_event_attr`, as far as its first published size.
#[repr(C)]
#[derive(Default)]
struct Attributes {
    kind: u32,
    size: u32,
    config: u64,
    sample_period: u64,
    sample_type: u64,
    read_format: u64,
    flags: u64,
    wakeup_events: u32,
    bp_type: u32,
    config1: u64,
}

const DISABLED: u64 = 1;
const EXCLUDE_KERNEL: u64 = 1 << 5;
const EXCLUDE_HV: u64 = 1 << 6;
const TOTAL_TIME_ENABLED: u64 = 1;
const TOTAL_TIME_RUNNING: u64 = 2;
const GROUP: u64 = 8;
const ENABLE: libc::Ioctl = 0x2400;
const DISABLE: libc::Ioctl = 0x2401;
const RESET: libc::Ioctl = 0x2403;
const WHOLE_GROUP: libc::c_ulong = 1;

fn open(config: u64, leader: i32) -> i32 {
    let attributes = Attributes {
        size: size_of::<Attributes>() as u32,
        config,
        read_format: GROUP | TOTAL_TIME_ENABLED | TOTAL_TIME_RUNNING,
        flags: EXCLUDE_KERNEL | EXCLUDE_HV | if leader < 0 { DISABLED } else { 0 },
        ..Default::default()
    };
    // SAFETY: the attributes live through the call, which only reads them.
    let fd = unsafe { libc::syscall(libc::SYS_perf_event_open, &attributes, 0, -1, leader, 0) };
    assert!(fd >= 0, "perf_event_open: {}", std::io::Error::last_os_error());
    fd as i32
}

/// Cycles and instructions of this thread in one group.
pub struct Counters {
    leader: i32,
    enabled: u64,
    running: u64,
}

impl Counters {
    pub fn new() -> Self {
        let leader = open(0, -1); // cycles
        open(1, leader); // instructions
        Self {
            leader,
            enabled: 0,
            running: 0,
        }
    }

    pub fn start(&self) {
        // SAFETY: the two calls take the group's file and an integer.
        unsafe {
            libc::ioctl(self.leader, RESET, WHOLE_GROUP);
            libc::ioctl(self.leader, ENABLE, WHOLE_GROUP);
        }
    }

    /// Cycles and instructions, or `None` if the group was off the CPU for a
    /// part of the region.
    pub fn stop(&mut self) -> Option<(u64, u64)> {
        // Number of events, time enabled, time running, then the values
        let mut data = [0u64; 5];
        // SAFETY: the buffer is as long as what is asked for.
        unsafe {
            libc::ioctl(self.leader, DISABLE, WHOLE_GROUP);
            let read = libc::read(self.leader, data.as_mut_ptr().cast(), size_of_val(&data));
            assert!(read > 0, "reading the counters");
        }
        // RESET clears the counts but not the times
        let (enabled, running) = (data[1] - self.enabled, data[2] - self.running);
        (self.enabled, self.running) = (data[1], data[2]);
        (running != 0 && running == enabled).then_some((data[3], data[4]))
    }
}

/// The bytes glibc's allocator has in use, its own headers included.
pub fn heap_in_use() -> usize {
    // SAFETY: mallinfo2 reads the allocator's counts and takes no argument
    let info = unsafe { libc::mallinfo2() };
    info.uordblks + info.hblkhd
}
