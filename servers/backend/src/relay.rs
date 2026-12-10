//! Coturn REST credential primitive; no HTTP route or production grant constructor.
//! M2 must provide verified grants + an authoritative current lease before wiring.
use base64::{engine::general_purpose::STANDARD, Engine};
use hmac::{Hmac, Mac};
use serde::Serialize;
use sha1::Sha1;
use std::{fmt, net::IpAddr};
use uuid::Uuid;
use zeroize::{Zeroize, Zeroizing};

#[derive(Debug, PartialEq, Eq)]
pub enum RelayError {
    InvalidConfiguration,
    InvalidEndpoint,
    Unauthorized,
    Expired,
}

#[derive(Clone)]
pub struct TurnEndpoint {
    uri: String,
    tls: bool,
    udp: bool,
}

impl fmt::Debug for TurnEndpoint {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str("TurnEndpoint([redacted])")
    }
}

impl TurnEndpoint {
    /// Deliberately narrow TURN URI grammar: explicit port and transport, no
    /// userinfo, paths, fragments, whitespace or arbitrary query parameters.
    pub fn parse(uri: &str) -> Result<Self, RelayError> {
        if uri.len() > 512 || !uri.is_ascii() || uri.bytes().any(|b| b.is_ascii_whitespace()) {
            return Err(RelayError::InvalidEndpoint);
        }
        let (tls, rest) = if let Some(rest) = uri.strip_prefix("turns:") {
            (true, rest)
        } else if let Some(rest) = uri.strip_prefix("turn:") {
            (false, rest)
        } else {
            return Err(RelayError::InvalidEndpoint);
        };
        let (authority, transport) = rest
            .split_once("?transport=")
            .ok_or(RelayError::InvalidEndpoint)?;
        let udp = match transport {
            "udp" if !tls => true,
            "tcp" => false,
            _ => return Err(RelayError::InvalidEndpoint),
        };
        let (host, port) = if let Some(bracketed) = authority.strip_prefix('[') {
            let (host, port) = bracketed
                .split_once("]:")
                .ok_or(RelayError::InvalidEndpoint)?;
            if !matches!(host.parse::<IpAddr>(), Ok(IpAddr::V6(_))) {
                return Err(RelayError::InvalidEndpoint);
            }
            (host, port)
        } else {
            let (host, port) = authority
                .rsplit_once(':')
                .ok_or(RelayError::InvalidEndpoint)?;
            if !valid_host(host) {
                return Err(RelayError::InvalidEndpoint);
            }
            (host, port)
        };
        if host.is_empty()
            || port.is_empty()
            || !port.bytes().all(|b| b.is_ascii_digit())
            || port.parse::<u16>().ok().filter(|p| *p != 0).is_none()
        {
            return Err(RelayError::InvalidEndpoint);
        }
        Ok(Self {
            uri: uri.into(),
            tls,
            udp,
        })
    }
}

fn valid_host(host: &str) -> bool {
    !host.is_empty()
        && host.len() <= 253
        && host.split('.').all(|label| {
            !label.is_empty()
                && label.len() <= 63
                && !label.starts_with('-')
                && !label.ends_with('-')
                && label
                    .bytes()
                    .all(|b| b.is_ascii_alphanumeric() || b == b'-')
        })
}

// No public or crate-wide factory exists yet. Only this module's tests construct
// synthetic grants. M2 integration must add a trusted verified-session constructor.
pub struct AuthorizedRelaySession {
    session_id: Uuid,
    controller_id: Uuid,
    host_id: Uuid,
    authorization_expires_at: u64,
    lease_expires_at: u64,
    revoked: bool,
}

#[derive(Serialize)]
pub struct TurnCredentials {
    pub urls: Vec<String>,
    pub username: String,
    pub credential: String,
    pub expires_at: u64,
}
impl fmt::Debug for TurnCredentials {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str("TurnCredentials([redacted])")
    }
}
impl Drop for TurnCredentials {
    fn drop(&mut self) {
        self.credential.zeroize();
        self.username.zeroize();
    }
}

pub struct TurnIssuer {
    secret: Zeroizing<Vec<u8>>,
    endpoints: Vec<TurnEndpoint>,
    ttl_seconds: u64,
}
impl fmt::Debug for TurnIssuer {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str("TurnIssuer([redacted])")
    }
}

impl TurnIssuer {
    /// Secret is exact key bytes loaded by a future secret-file integration. No
    /// trimming, plaintext env secret, default key or secret logging is provided.
    pub fn new(
        secret: Vec<u8>,
        endpoints: Vec<TurnEndpoint>,
        ttl_seconds: u64,
    ) -> Result<Self, RelayError> {
        let secret = Zeroizing::new(secret);
        if !(32..=256).contains(&secret.len())
            || secret.windows(2).all(|pair| pair[0] == pair[1])
            || !(30..=600).contains(&ttl_seconds)
            || endpoints.is_empty()
            || endpoints.len() > 8
            || !endpoints.iter().any(|e| e.tls)
            || !endpoints.iter().any(|e| e.udp)
        {
            return Err(RelayError::InvalidConfiguration);
        }
        Ok(Self {
            secret,
            endpoints,
            ttl_seconds,
        })
    }

    /// `now` is server Unix seconds, never a client-provided timestamp. Requester
    /// comes from authentication. This primitive does not perform DB/lease lookup.
    pub fn issue(
        &self,
        session: &AuthorizedRelaySession,
        requester: Uuid,
        now: u64,
    ) -> Result<TurnCredentials, RelayError> {
        if session.revoked
            || session.session_id.is_nil()
            || session.controller_id.is_nil()
            || session.host_id.is_nil()
            || session.controller_id == session.host_id
            || (requester != session.controller_id && requester != session.host_id)
        {
            return Err(RelayError::Unauthorized);
        }
        let expires_at = now
            .checked_add(self.ttl_seconds)
            .ok_or(RelayError::Expired)?
            .min(session.authorization_expires_at)
            .min(session.lease_expires_at);
        if expires_at <= now {
            return Err(RelayError::Expired);
        }
        let username = format!("{expires_at}:{}:{requester}", session.session_id);
        let credential = coturn_password(&self.secret, username.as_bytes())?;
        Ok(TurnCredentials {
            urls: self.endpoints.iter().map(|e| e.uri.clone()).collect(),
            username,
            credential,
            expires_at,
        })
    }
}

fn coturn_password(secret: &[u8], username: &[u8]) -> Result<String, RelayError> {
    // Legacy coturn REST interoperability requires HMAC-SHA1, not bare SHA1.
    // Do not use SHA1 for signatures, identity, token hashes or new crypto designs.
    let mut mac =
        Hmac::<Sha1>::new_from_slice(secret).map_err(|_| RelayError::InvalidConfiguration)?;
    mac.update(username);
    Ok(STANDARD.encode(mac.finalize().into_bytes()))
}

#[cfg(test)]
mod tests {
    use super::*;
    fn endpoints() -> Vec<TurnEndpoint> {
        [
            "turn:relay.example.test:3478?transport=udp",
            "turn:relay.example.test:3478?transport=tcp",
            "turns:relay.example.test:5349?transport=tcp",
        ]
        .into_iter()
        .map(|u| TurnEndpoint::parse(u).expect("fixture URI"))
        .collect()
    }
    fn issuer() -> TurnIssuer {
        TurnIssuer::new((0..32).collect(), endpoints(), 300).expect("fixture issuer")
    }
    fn grant() -> AuthorizedRelaySession {
        AuthorizedRelaySession {
            session_id: Uuid::from_u128(1),
            controller_id: Uuid::from_u128(2),
            host_id: Uuid::from_u128(3),
            authorization_expires_at: 2000,
            lease_expires_at: 1500,
            revoked: false,
        }
    }
    #[test]
    fn hmac_matches_rfc2202_known_answer() {
        let expected = [
            0xb6, 0x17, 0x31, 0x86, 0x55, 0x05, 0x72, 0x64, 0xe2, 0x8b, 0xc0, 0xb6, 0xfb, 0x37,
            0x8c, 0x8e, 0xf1, 0x46, 0xbe, 0x00,
        ];
        let password = coturn_password(&[0x0b; 20], b"Hi There").expect("MAC");
        assert_eq!(STANDARD.decode(password).expect("base64"), expected);
    }
    #[test]
    fn expires_at_shortest_authority_boundary() {
        let mut session = grant();
        assert_eq!(
            issuer()
                .issue(&session, session.controller_id, 1000)
                .expect("grant")
                .expires_at,
            1300
        );
        session.lease_expires_at = 1100;
        assert_eq!(
            issuer()
                .issue(&session, session.controller_id, 1000)
                .expect("grant")
                .expires_at,
            1100
        );
        session.authorization_expires_at = 1050;
        assert_eq!(
            issuer()
                .issue(&session, session.host_id, 1000)
                .expect("grant")
                .expires_at,
            1050
        );
    }
    #[test]
    fn rejects_wrong_peer_revoked_expired_and_overflow() {
        let mut session = grant();
        assert_eq!(
            issuer()
                .issue(&session, Uuid::from_u128(4), 1000)
                .unwrap_err(),
            RelayError::Unauthorized
        );
        assert_eq!(
            issuer().issue(&session, session.host_id, 1500).unwrap_err(),
            RelayError::Expired
        );
        assert_eq!(
            issuer()
                .issue(&session, session.host_id, u64::MAX)
                .unwrap_err(),
            RelayError::Expired
        );
        session.revoked = true;
        assert_eq!(
            issuer().issue(&session, session.host_id, 1000).unwrap_err(),
            RelayError::Unauthorized
        );
    }
    #[test]
    fn identities_change_credentials_and_debug_is_redacted() {
        let session = grant();
        let a = issuer()
            .issue(&session, session.host_id, 1000)
            .expect("grant");
        let b = issuer()
            .issue(&session, session.controller_id, 1000)
            .expect("grant");
        assert_ne!(a.credential, b.credential);
        assert!(a.username.starts_with("1300:"));
        assert_eq!(format!("{a:?}"), "TurnCredentials([redacted])");
        assert_eq!(format!("{:?}", issuer()), "TurnIssuer([redacted])");
    }
    #[test]
    fn rejects_weak_configuration() {
        assert!(TurnIssuer::new(vec![0; 31], endpoints(), 300).is_err());
        assert!(TurnIssuer::new(vec![0; 32], endpoints(), 300).is_err());
        assert!(TurnIssuer::new((0..32).collect(), endpoints(), 601).is_err());
        assert!(TurnIssuer::new((0..32).collect(), endpoints(), 0).is_err());
        assert!(TurnIssuer::new((0..32).collect(), vec![], 300).is_err());
        assert!(TurnIssuer::new((0..32).collect(), vec![endpoints()[0].clone()], 300).is_err());
    }
    #[test]
    fn strict_turn_uri_contract() {
        assert!(TurnEndpoint::parse("turn:[2001:db8::1]:3478?transport=udp").is_ok());
        for uri in [
            "https://relay.test",
            "turn:host:0?transport=udp",
            "turn:host:65536?transport=udp",
            "turn:host:3478",
            "turns:host:5349?transport=udp",
            "turn:user:pass@host:3478?transport=udp",
            "turn:host:3478?transport=tcp&secret=x",
            "turn:host/path:3478?transport=udp",
            "turn:host:3478?transport=udp\n",
        ] {
            assert!(
                TurnEndpoint::parse(uri).is_err(),
                "accepted invalid fixture"
            );
        }
    }
}
