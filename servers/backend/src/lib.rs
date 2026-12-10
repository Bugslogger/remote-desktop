use axum::{http::StatusCode, routing::get, Router};
pub mod relay;
pub mod security;

pub fn router() -> Router {
    Router::new()
        .route("/health/live", get(|| async { StatusCode::OK }))
        // Deliberately unavailable until DB/cache/auth initialization is real.
        .route(
            "/health/ready",
            get(|| async { StatusCode::SERVICE_UNAVAILABLE }),
        )
}

#[cfg(test)]
mod tests {
    use super::*;
    use axum::{body::Body, http::Request};
    use tower::ServiceExt;
    #[tokio::test]
    async fn health_does_not_claim_readiness() {
        for (path, expected) in [
            ("/health/live", StatusCode::OK),
            ("/health/ready", StatusCode::SERVICE_UNAVAILABLE),
            ("/v1/ws", StatusCode::NOT_FOUND),
            ("/metrics", StatusCode::NOT_FOUND),
        ] {
            let response = router()
                .oneshot(
                    Request::builder()
                        .uri(path)
                        .body(Body::empty())
                        .expect("test request"),
                )
                .await
                .expect("router response");
            assert_eq!(response.status(), expected);
        }
    }
}
