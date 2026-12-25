package main

import (
	"context"
	"crypto/tls"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net"

	"golang.org/x/oauth2"
)

// Only local labels and numeric HTTP statuses may reach diagnostics.
type providerError string

func (e providerError) Error() string { return string(e) }

func failureReason(err error) string {
	if e, ok := errors.AsType[providerError](err); ok {
		return string(e)
	}
	if errors.Is(err, context.DeadlineExceeded) {
		return "timeout"
	}
	return "unknown error"
}

func connectionError(err error) providerError {
	if errors.Is(err, context.DeadlineExceeded) {
		return "timeout"
	}
	if _, ok := errors.AsType[*net.DNSError](err); ok {
		return "DNS lookup failed"
	}
	if _, ok := errors.AsType[*tls.CertificateVerificationError](err); ok {
		return "TLS certificate verification failed"
	}
	return "connection failed"
}

func tokenError(err error) providerError {
	e, ok := errors.AsType[*oauth2.RetrieveError](err)
	if !ok {
		return "Google token refresh failed, " + connectionError(err)
	}
	switch e.ErrorCode {
	case "invalid_grant":
		return "Google token refresh rejected, run -authorize-google"
	case "invalid_client":
		return "Google OAuth client rejected"
	}
	if e.Response == nil {
		return "Google token refresh failed"
	}
	return providerError(fmt.Sprintf("Google token refresh HTTP %d", e.Response.StatusCode))
}

func httpFailure(status int, body io.Reader) providerError {
	reason := providerError(fmt.Sprintf("HTTP %d", status))
	if status != 403 {
		return reason
	}
	var response struct {
		Error struct {
			Errors  []struct{ Reason string }
			Details []struct{ Reason string }
		}
	}
	if json.NewDecoder(io.LimitReader(body, 16384)).Decode(&response) != nil {
		return reason
	}
	for _, entry := range append(response.Error.Errors, response.Error.Details...) {
		switch entry.Reason {
		case "accessNotConfigured", "SERVICE_DISABLED":
			return reason + ", API disabled"
		case "insufficientPermissions", "ACCESS_TOKEN_SCOPE_INSUFFICIENT":
			return reason + ", insufficient permissions"
		case "rateLimitExceeded", "userRateLimitExceeded", "quotaExceeded":
			return reason + ", quota or rate limit"
		}
	}
	return reason
}
