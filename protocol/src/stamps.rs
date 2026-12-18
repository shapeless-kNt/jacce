use super::*;
use lxmf_lite_core::stamp::{Progress, StampKind, StampSearch};

pub struct RsHandheldStamp {
    search: StampSearch,
}
const _: () = assert!(core::mem::size_of::<RsHandheldStamp>() <= 384);

pub const RS_HANDHELD_STAMP_COST_MAX_FP: u16 = 20 * 256;

#[repr(C)]
pub struct RsHandheldStampProgress {
    pub attempts: u64,
    pub stamp: [u8; 32],
    pub completed_rounds: u16,
    pub total_rounds: u16,

    pub value_fp: u16,

    pub state: u8,
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_stamp_create(
    material: *const [u8; 32],
    kind: u8,
    cost_fp: u16,
    seed: *const [u8; 32],
    attempt_limit: u64,
    out: *mut *mut RsHandheldStamp,
) -> RsHandheldStatus {
    guard(|| {
        if material.is_null()
            || seed.is_null()
            || out.is_null()
            || kind > 1
            || attempt_limit > 8_388_608
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if cost_fp > RS_HANDHELD_STAMP_COST_MAX_FP {
            return RsHandheldStatus::ErrUnsupported;
        }
        let kind = if kind == 0 {
            StampKind::Message
        } else {
            StampKind::Propagation
        };

        let Ok(search) = StampSearch::new_fp(
            unsafe { *material },
            kind,
            cost_fp,
            unsafe { *seed },
            attempt_limit,
        ) else {
            return RsHandheldStatus::ErrUnsupported;
        };
        let layout = core::alloc::Layout::new::<RsHandheldStamp>();

        let raw = unsafe { alloc::alloc::alloc(layout) } as *mut RsHandheldStamp;
        if raw.is_null() {
            return RsHandheldStatus::ErrInternal;
        }
        unsafe {
            raw.write(RsHandheldStamp { search });
            *out = raw;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_stamp_step(
    job: *mut RsHandheldStamp,
    round_budget: u16,
    attempt_budget: u32,
    out: *mut RsHandheldStampProgress,
) -> RsHandheldStatus {
    guard(|| {
        if job.is_null() || out.is_null() || round_budget > 4 || attempt_budget > 1024 {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let search = unsafe { &mut (*job).search };
        let progress = search.step(round_budget, attempt_budget);
        let mut result = RsHandheldStampProgress {
            attempts: search.attempts(),
            stamp: [0; 32],
            completed_rounds: 0,
            total_rounds: 0,
            value_fp: 0,
            state: 0,
        };
        match progress {
            Progress::Preparing { completed, total } => {
                result.completed_rounds = completed;
                result.total_rounds = total;
            }
            Progress::Searching { .. } => result.state = 1,
            Progress::Complete { stamp, value } => {
                result.state = 2;
                result.stamp = stamp;
                result.value_fp = u16::try_from(value).unwrap_or(u16::MAX);
            }
            Progress::Exhausted => result.state = 3,
            Progress::Cancelled => result.state = 4,
        }
        unsafe {
            *out = result;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_stamp_cancel(job: *mut RsHandheldStamp) -> RsHandheldStatus {
    guard(|| {
        if job.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        unsafe {
            (*job).search.cancel();
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_stamp_destroy(job: *mut RsHandheldStamp) {
    if !job.is_null() {

        unsafe {
            drop(Box::from_raw(job));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn progress() -> RsHandheldStampProgress {
        RsHandheldStampProgress {
            attempts: 0,
            stamp: [0; 32],
            completed_rounds: 0,
            total_rounds: 0,
            value_fp: 0,
            state: 99,
        }
    }
    #[test]
    fn bounded_ffi_work_cancellation_and_free_cost() {
        unsafe {
            let mut job = core::ptr::null_mut();
            let mut out = progress();
            assert_eq!(
                rs_handheld_stamp_create(&[1; 32], 1, 20 * 256 + 1, &[2; 32], 10, &mut job),
                RsHandheldStatus::ErrUnsupported
            );
            assert!(job.is_null());
            assert_eq!(
                rs_handheld_stamp_create(&[1; 32], 1, 16 * 256, &[2; 32], 10, &mut job),
                RsHandheldStatus::Ok
            );
            assert_eq!(
                rs_handheld_stamp_step(job, 5, 0, &mut out),
                RsHandheldStatus::ErrInvalidArg
            );
            assert_eq!(out.state, 99);
            assert_eq!(
                rs_handheld_stamp_step(job, 1, 16, &mut out),
                RsHandheldStatus::Ok
            );
            assert_eq!(
                (
                    out.state,
                    out.completed_rounds,
                    out.total_rounds,
                    out.attempts
                ),
                (0, 1, 1000, 0)
            );
            rs_handheld_stamp_cancel(job);
            rs_handheld_stamp_step(job, 4, 1024, &mut out);
            assert_eq!(out.state, 4);
            rs_handheld_stamp_destroy(job);
            assert_eq!(
                rs_handheld_stamp_create(&[1; 32], 1, 0, &[2; 32], 0, &mut job),
                RsHandheldStatus::Ok
            );

            rs_handheld_stamp_step(job, 0, 0, &mut out);
            assert_eq!(out.state, 3);
            rs_handheld_stamp_cancel(job);
            rs_handheld_stamp_step(job, 0, 0, &mut out);
            assert_eq!(out.state, 3);
            rs_handheld_stamp_destroy(job);

            assert_eq!(
                rs_handheld_stamp_create(&[1; 32], 1, 0, &[2; 32], 1, &mut job),
                RsHandheldStatus::Ok
            );
            for _ in 0..250 {
                rs_handheld_stamp_step(job, 4, 0, &mut out);
            }
            rs_handheld_stamp_step(job, 0, 1, &mut out);
            assert_eq!((out.state, out.stamp), (2, [2; 32]));
            rs_handheld_stamp_cancel(job);
            rs_handheld_stamp_step(job, 0, 0, &mut out);
            assert_eq!(out.state, 2);
            rs_handheld_stamp_destroy(job);
        }
    }
    #[test]
    fn ffi_search_slices_match_the_lite_owner() {
        unsafe {
            let mut job = core::ptr::null_mut();
            let mut out = progress();
            assert_eq!(
                rs_handheld_stamp_create(&[3; 32], 1, 8 * 256 + 128, &[4; 32], 8192, &mut job),
                RsHandheldStatus::Ok
            );
            for _ in 0..250 {
                rs_handheld_stamp_step(job, 4, 0, &mut out);
            }
            assert_eq!((out.state, out.attempts), (1, 0));
            for _ in 0..512 {
                rs_handheld_stamp_step(job, 0, 16, &mut out);
                if out.state == 2 {
                    break;
                }
            }
            let mut trusted =
                StampSearch::new([3; 32], StampKind::Propagation, 8.5, [4; 32], 8192).unwrap();
            trusted.step(1000, 0);
            let expected = trusted.step(0, 8192);
            assert_eq!(
                expected,
                Progress::Complete {
                    stamp: out.stamp,
                    value: u32::from(out.value_fp)
                }
            );
            assert_eq!(out.attempts, trusted.attempts());
            rs_handheld_stamp_destroy(job);
        }
    }
}
