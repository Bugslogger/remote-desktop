use remotedesk_protocol::{parse_request, valid_device_id, MAX_SIGNAL_BYTES};

const VALID: &[u8] = br#"{"v":1,"type":"session.request","request_id":"e0d02426-6729-4fd8-bff6-23360089174a","seq":1,"sent_at":100000,"payload":{"target":"987654321","permission":"view"}}"#;

#[test]
fn exact_size_utf8_depth_duplicate_fields_and_trailing_data() {
    let mut boundary = VALID.to_vec();
    boundary.resize(MAX_SIGNAL_BYTES, b' ');
    assert!(parse_request(&boundary, "123456789").is_ok());
    boundary.push(b' ');
    assert!(parse_request(&boundary, "123456789").is_err());
    for bytes in [
        b"\xff\xfe".as_slice(),
        b"null",
        b"[]",
        b"{}",
        b"{\"v\":1,\"v\":1}",
    ] {
        assert!(parse_request(bytes, "123456789").is_err());
    }
    let mut trailing = VALID.to_vec();
    trailing.extend_from_slice(b"{}");
    assert!(parse_request(&trailing, "123456789").is_err());
    let deep = format!("{}0{}", "[".repeat(200), "]".repeat(200));
    assert!(parse_request(deep.as_bytes(), "123456789").is_err());
    let valid = std::str::from_utf8(VALID).expect("fixture");
    let duplicate = valid.replacen("\"v\":1", "\"v\":1,\"v\":1", 1);
    assert!(parse_request(duplicate.as_bytes(), "123456789").is_err());
    let duplicate_permission = valid.replacen(
        "\"permission\":\"view\"",
        "\"permission\":\"view\",\"permission\":\"control\"",
        1,
    );
    assert!(parse_request(duplicate_permission.as_bytes(), "123456789").is_err());
}

#[test]
fn deterministic_mutation_corpus_preserves_parser_invariants() {
    // Reproducible mutation smoke test, not coverage-guided fuzzing or a security proof.
    let mut state = 0x8675309_u64;
    for iteration in 0..8192 {
        let mut bytes = if iteration % 2 == 0 {
            VALID.to_vec()
        } else {
            vec![0; iteration % 4096]
        };
        for _ in 0..8 {
            state = state.wrapping_mul(6364136223846793005).wrapping_add(1);
            if !bytes.is_empty() {
                let index = state as usize % bytes.len();
                bytes[index] = (state >> 32) as u8;
            }
        }
        if let Ok(parsed) = parse_request(&bytes, "123456789") {
            assert_eq!(parsed.v, 1);
            assert_eq!(parsed.kind, "session.request");
            assert!(parsed.seq > 0 && !parsed.request_id.is_nil());
            assert!(valid_device_id(&parsed.payload.target));
            assert_ne!(parsed.payload.target, "123456789");
        }
    }
}
