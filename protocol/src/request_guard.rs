//! Per-authenticated-connection freshness/replay guard. Does not authenticate or
//! replace durable request idempotency, distributed leases or cross-socket replay storage.
use crate::{parse_request, ProtocolError, RequestEnvelope};
use std::collections::VecDeque;
use uuid::Uuid;

#[derive(Debug, PartialEq, Eq)]
pub enum GuardError {
    Protocol(ProtocolError),
    Stale,
    Replay,
    Capacity,
    ClockRollback,
}

pub struct RequestGuard {
    sender: String,
    sequence: u64,
    seen: VecDeque<(Uuid, u64)>,
    last_now: Option<u64>,
}
impl RequestGuard {
    pub fn new(authenticated_sender: &str) -> Result<Self, ProtocolError> {
        if !crate::valid_device_id(authenticated_sender) {
            return Err(ProtocolError::InvalidId);
        }
        Ok(Self {
            sender: authenticated_sender.into(),
            sequence: 0,
            seen: VecDeque::new(),
            last_now: None,
        })
    }
    /// Server Unix milliseconds. Max age 60s, max forward skew 5s. Reject full
    /// replay storage rather than evicting still-live IDs. No network side effects.
    pub fn accept(&mut self, bytes: &[u8], now: u64) -> Result<RequestEnvelope, GuardError> {
        let message = parse_request(bytes, &self.sender).map_err(GuardError::Protocol)?;
        if self.last_now.is_some_and(|previous| now < previous) {
            return Err(GuardError::ClockRollback);
        }
        self.last_now = Some(now);
        if (message.sent_at > now && message.sent_at - now > 5000)
            || (message.sent_at <= now && now - message.sent_at > 60000)
        {
            return Err(GuardError::Stale);
        }
        while self
            .seen
            .front()
            .is_some_and(|(_, accepted)| now - accepted > 65000)
        {
            self.seen.pop_front();
        }
        if message.seq <= self.sequence || self.seen.iter().any(|(id, _)| *id == message.request_id)
        {
            return Err(GuardError::Replay);
        }
        if self.seen.len() >= 256 {
            return Err(GuardError::Capacity);
        }
        self.sequence = message.seq;
        self.seen.push_back((message.request_id, now));
        Ok(message)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn packet(id: u128, seq: u64, sent_at: u64) -> Vec<u8> {
        serde_json::to_vec(&serde_json::json!({"v":1,"type":"session.request","request_id":Uuid::from_u128(id),"seq":seq,"sent_at":sent_at,"payload":{"target":"987654321","permission":"view"}})).expect("fixture")
    }
    #[test]
    fn rejects_duplicate_id_sequence_and_expired_or_future_messages() {
        let mut guard = RequestGuard::new("123456789").expect("sender");
        assert!(guard.accept(&packet(1, 1, 100000), 100000).is_ok());
        assert_eq!(
            guard.accept(&packet(1, 2, 100000), 100000).unwrap_err(),
            GuardError::Replay
        );
        assert_eq!(
            guard.accept(&packet(2, 1, 100000), 100000).unwrap_err(),
            GuardError::Replay
        );
        assert_eq!(
            guard.accept(&packet(2, 2, 0), 100000).unwrap_err(),
            GuardError::Stale
        );
        assert_eq!(
            guard.accept(&packet(2, 2, 105001), 100000).unwrap_err(),
            GuardError::Stale
        );
        assert!(guard.accept(&packet(2, 2, 105000), 100000).is_ok());
        assert_eq!(
            guard.accept(&packet(3, 3, 99999), 99999).unwrap_err(),
            GuardError::ClockRollback
        );
    }
    #[test]
    fn bounded_replay_memory_does_not_evict_live_requests() {
        let mut guard = RequestGuard::new("123456789").expect("sender");
        for i in 1..=256 {
            assert!(guard.accept(&packet(i, i as u64, 100000), 100000).is_ok());
        }
        assert_eq!(
            guard.accept(&packet(257, 257, 100000), 100000).unwrap_err(),
            GuardError::Capacity
        );
        assert!(guard.accept(&packet(257, 257, 165001), 165001).is_ok());
    }
}
