//! Initial strict session-request contract. Not an authentication boundary.
use serde::{Deserialize, Serialize};
use uuid::Uuid;
pub mod request_guard;

pub const MAX_SIGNAL_BYTES: usize = 64 * 1024;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Permission {
    View,
    Control,
}

#[derive(Debug, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct SessionRequest {
    pub target: String,
    pub permission: Permission,
}

#[derive(Debug, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct RequestEnvelope {
    pub v: u8,
    #[serde(rename = "type")]
    pub kind: String,
    pub request_id: Uuid,
    pub seq: u64,
    /// Unix milliseconds; freshness must also be checked by authenticated routing.
    pub sent_at: u64,
    pub payload: SessionRequest,
}

#[derive(Debug, PartialEq, Eq)]
pub enum ProtocolError {
    TooLarge,
    Malformed,
    VersionMismatch,
    UnsupportedType,
    InvalidId,
    SelfConnection,
    InvalidSequence,
}

pub fn valid_device_id(id: &str) -> bool {
    id.len() == 9 && id.as_bytes()[0] != b'0' && id.bytes().all(|b| b.is_ascii_digit())
}

/// Caller supplies identity from authentication, never from a claimed JSON sender.
/// Replay, freshness, rate limits and routing are M2 work and are not provided here.
pub fn parse_request(
    bytes: &[u8],
    authenticated_sender: &str,
) -> Result<RequestEnvelope, ProtocolError> {
    if bytes.len() > MAX_SIGNAL_BYTES {
        return Err(ProtocolError::TooLarge);
    }
    let message: RequestEnvelope =
        serde_json::from_slice(bytes).map_err(|_| ProtocolError::Malformed)?;
    if message.v != 1 {
        return Err(ProtocolError::VersionMismatch);
    }
    if message.kind != "session.request" {
        return Err(ProtocolError::UnsupportedType);
    }
    if !valid_device_id(authenticated_sender) || !valid_device_id(&message.payload.target) {
        return Err(ProtocolError::InvalidId);
    }
    if message.payload.target == authenticated_sender {
        return Err(ProtocolError::SelfConnection);
    }
    if message.seq == 0 || message.request_id.is_nil() {
        return Err(ProtocolError::InvalidSequence);
    }
    Ok(message)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn request() -> serde_json::Value {
        serde_json::json!({"v":1,"type":"session.request","request_id":"e0d02426-6729-4fd8-bff6-23360089174a","seq":1,"sent_at":0,"payload":{"target":"987654321","permission":"view"}})
    }
    fn parse(value: serde_json::Value) -> Result<RequestEnvelope, ProtocolError> {
        parse_request(&serde_json::to_vec(&value).expect("fixture"), "123456789")
    }
    #[test]
    fn accepts_view_request() {
        assert_eq!(
            parse(request()).expect("valid request").payload.permission,
            Permission::View
        );
    }
    #[test]
    fn rejects_spoofed_sender_and_unknown_fields() {
        let mut value = request();
        value["sender"] = "111111111".into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::Malformed);
        let mut value = request();
        value["payload"]["shell"] = "command".into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::Malformed);
    }
    #[test]
    fn rejects_versions_types_and_sequences() {
        let mut value = request();
        value["v"] = 2.into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::VersionMismatch);
        let mut value = request();
        value["type"] = "webrtc.offer".into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::UnsupportedType);
        let mut value = request();
        value["seq"] = 0.into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::InvalidSequence);
    }
    #[test]
    fn rejects_invalid_ids_and_self_connection() {
        for id in ["012345678", "123", "abcdefghi", "１２３４５６７８９"] {
            let mut value = request();
            value["payload"]["target"] = id.into();
            assert_eq!(parse(value).unwrap_err(), ProtocolError::InvalidId);
        }
        let mut value = request();
        value["payload"]["target"] = "123456789".into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::SelfConnection);
    }
    #[test]
    fn rejects_oversized_and_malformed_messages() {
        assert_eq!(
            parse_request(&vec![b' '; MAX_SIGNAL_BYTES + 1], "123456789").unwrap_err(),
            ProtocolError::TooLarge
        );
        assert_eq!(
            parse_request(b"{", "123456789").unwrap_err(),
            ProtocolError::Malformed
        );
        let mut value = request();
        value["payload"]["permission"] = "admin".into();
        assert_eq!(parse(value).unwrap_err(), ProtocolError::Malformed);
    }
}
