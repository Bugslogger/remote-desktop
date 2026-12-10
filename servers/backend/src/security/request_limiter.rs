//! Bounded single-replica request admission. Integrate only with authenticated
//! device IDs and a trusted connection IP; never trust caller-provided identity/XFF.
use std::{collections::HashMap, net::IpAddr, sync::Mutex};
use uuid::Uuid;

#[derive(Debug, PartialEq, Eq)]
pub enum LimitError {
    InvalidConfiguration,
    InvalidIdentity,
    RateLimited,
    Capacity,
    ClockRollback,
    Unavailable,
}

pub struct RequestLimiter {
    state: Mutex<State>,
    max_keys: usize,
}
#[derive(Default)]
struct State {
    devices: HashMap<Uuid, Window>,
    ips: HashMap<IpAddr, Window>,
    last_now: u64,
}
struct Window {
    started: u64,
    count: u32,
}

impl RequestLimiter {
    /// Per-map capacity, not a per-user allowance. No eviction of active counters.
    pub fn new(max_keys: usize) -> Result<Self, LimitError> {
        if max_keys == 0 || max_keys > 100_000 {
            return Err(LimitError::InvalidConfiguration);
        }
        Ok(Self {
            state: Mutex::new(State::default()),
            max_keys,
        })
    }

    /// Fixed 60-second windows, 5/device and 20/IP. Both limits are checked and
    /// consumed atomically; denial does not spend the other identity's budget.
    /// `now` is trusted monotonic server seconds. No logs retain IP/device values.
    pub fn admit(&self, device: Uuid, ip: IpAddr, now: u64) -> Result<(), LimitError> {
        if device.is_nil() {
            return Err(LimitError::InvalidIdentity);
        }
        let ip = match ip {
            IpAddr::V6(v6) => v6.to_ipv4_mapped().map(IpAddr::V4).unwrap_or(ip),
            _ => ip,
        };
        let mut state = self.state.lock().map_err(|_| LimitError::Unavailable)?;
        if now < state.last_now {
            return Err(LimitError::ClockRollback);
        }
        state.last_now = now;
        state.devices.retain(|_, w| now - w.started < 60);
        state.ips.retain(|_, w| now - w.started < 60);
        if state.devices.get(&device).is_some_and(|w| w.count >= 5)
            || state.ips.get(&ip).is_some_and(|w| w.count >= 20)
        {
            return Err(LimitError::RateLimited);
        }
        if (!state.devices.contains_key(&device) && state.devices.len() >= self.max_keys)
            || (!state.ips.contains_key(&ip) && state.ips.len() >= self.max_keys)
        {
            return Err(LimitError::Capacity);
        }
        state
            .devices
            .entry(device)
            .or_insert(Window {
                started: now,
                count: 0,
            })
            .count += 1;
        state
            .ips
            .entry(ip)
            .or_insert(Window {
                started: now,
                count: 0,
            })
            .count += 1;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{sync::Arc, thread};
    fn ip() -> IpAddr {
        "192.0.2.1".parse().expect("fixture")
    }
    #[test]
    fn per_device_limit_expires_at_window_boundary() {
        let limiter = RequestLimiter::new(32).expect("config");
        for _ in 0..5 {
            assert_eq!(limiter.admit(Uuid::from_u128(1), ip(), 0), Ok(()));
        }
        assert_eq!(
            limiter.admit(Uuid::from_u128(1), ip(), 59),
            Err(LimitError::RateLimited)
        );
        assert_eq!(limiter.admit(Uuid::from_u128(1), ip(), 60), Ok(()));
        assert_eq!(
            limiter.admit(Uuid::from_u128(1), ip(), 59),
            Err(LimitError::ClockRollback)
        );
    }
    #[test]
    fn shared_ip_and_mapped_ipv6_share_budget() {
        let limiter = RequestLimiter::new(64).expect("config");
        for i in 1..=20 {
            assert_eq!(limiter.admit(Uuid::from_u128(i), ip(), 0), Ok(()));
        }
        assert_eq!(
            limiter.admit(
                Uuid::from_u128(21),
                "::ffff:192.0.2.1".parse().expect("fixture"),
                0
            ),
            Err(LimitError::RateLimited)
        );
        assert_eq!(
            limiter.admit(
                Uuid::from_u128(21),
                "192.0.2.2".parse().expect("fixture"),
                0
            ),
            Ok(())
        );
    }
    #[test]
    fn capacity_fails_closed_without_evicting_active_limits() {
        let limiter = RequestLimiter::new(1).expect("config");
        assert_eq!(limiter.admit(Uuid::from_u128(1), ip(), 0), Ok(()));
        assert_eq!(
            limiter.admit(Uuid::from_u128(2), ip(), 0),
            Err(LimitError::Capacity)
        );
        assert_eq!(limiter.admit(Uuid::from_u128(2), ip(), 60), Ok(()));
        assert_eq!(
            limiter.admit(Uuid::nil(), ip(), 60),
            Err(LimitError::InvalidIdentity)
        );
        assert!(RequestLimiter::new(0).is_err());
    }
    #[test]
    fn parallel_requests_cannot_overspend_device_budget() {
        let limiter = Arc::new(RequestLimiter::new(32).expect("config"));
        let workers: Vec<_> = (0..64)
            .map(|_| {
                let limiter = Arc::clone(&limiter);
                thread::spawn(move || limiter.admit(Uuid::from_u128(1), ip(), 0).is_ok())
            })
            .collect();
        assert_eq!(
            workers
                .into_iter()
                .map(|w| usize::from(w.join().expect("worker")))
                .sum::<usize>(),
            5
        );
    }
}
