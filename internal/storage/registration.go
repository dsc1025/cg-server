package storage

import (
	"context"
	"database/sql"
	"errors"
	"time"
)

type RegistrationPolicy struct {
	Enabled         bool
	Interval, Limit int
}
type RegistrationResult struct {
	Status          string
	Remaining, Wait int
}

const quotaQuery = "SELECT last_success,daily_count FROM tbl_registration_quota WHERE source_ip=?"
const accountQuery = "SELECT 1 FROM tbl_user WHERE CdKey=? OR AccountID=? LIMIT 1"

func (p RegistrationPolicy) quota(last, now int64, used int) RegistrationResult {
	if now < 0 || last < 0 || last > now || used < 0 {
		return RegistrationResult{Status: "error"}
	}
	if (last+28800)/86400 != (now+28800)/86400 {
		used = 0
	}
	r := RegistrationResult{Status: "ok", Remaining: max(0, p.Limit-used)}
	if now-last < int64(p.Interval) {
		r.Wait = p.Interval - int(now-last)
	}
	if r.Remaining == 0 {
		r.Status = "limit"
		r.Wait = max(r.Wait, 86400-int((now+28800)%86400))
	} else if r.Wait > 0 {
		r.Status = "cooldown"
	}
	return r
}
func (s *Store) Registration(ctx context.Context, p RegistrationPolicy, ip, name, password string) RegistrationResult {
	return s.register(ctx, p, ip, name, password, time.Now)
}
func (s *Store) register(ctx context.Context, p RegistrationPolicy, ip, name, password string, clock func() time.Time) RegistrationResult {
	if !p.Enabled {
		return RegistrationResult{Status: "disabled"}
	}
	r := RegistrationResult{Status: "error"}
	if ip == "" || p.Limit < 1 || p.Interval < 0 {
		return r
	}
	var last int64
	var used int
	if name == "" {
		err := s.db.QueryRowContext(ctx, quotaQuery, ip).Scan(&last, &used)
		if err != nil && !errors.Is(err, sql.ErrNoRows) {
			return r
		}
		return p.quota(last, clock().Unix(), used)
	}
	rejected := errors.New("registration declined")
	var insertFailed bool
	var now int64
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		if _, err := tx.ExecContext(ctx, "INSERT INTO tbl_registration_quota (source_ip) VALUES (?) ON DUPLICATE KEY UPDATE source_ip=source_ip", ip); err != nil {
			return err
		}
		if err := tx.QueryRowContext(ctx, quotaQuery+" FOR UPDATE", ip).Scan(&last, &used); err != nil {
			return err
		}
		now = clock().Unix()
		r = p.quota(last, now, used)
		if r.Status != "ok" {
			return rejected
		}
		r.Status = "error"
		var exists int
		err := tx.QueryRowContext(ctx, accountQuery, name, name).Scan(&exists)
		if err == nil {
			r.Status = "duplicate"
			return rejected
		}
		if !errors.Is(err, sql.ErrNoRows) {
			return err
		}
		if _, err = tx.ExecContext(ctx, "INSERT INTO tbl_user (CdKey,AccountID,AccountPassWord,EnableFlg,UseFlg,TrialFlg) VALUES (?,?,?,1,1,?)", name, name, accountDigest(name, password), 8); err != nil {
			insertFailed = true
			return err
		}
		used = p.Limit - r.Remaining + 1
		return one(ctx, tx, "UPDATE tbl_registration_quota SET last_success=?,daily_count=? WHERE source_ip=?", now, used, ip)
	})
	if err == nil {
		r = p.quota(now, now, used)
		r.Status = "ok"
	} else if errors.Is(err, ErrUncertain) {
		r.Status = "error"
	} else if insertFailed {
		var exists int
		if s.db.QueryRowContext(ctx, accountQuery, name, name).Scan(&exists) == nil {
			r.Status = "duplicate"
		}
	}
	return r
}
