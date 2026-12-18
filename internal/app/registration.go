package app

import (
	"context"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"os"
	"strconv"
	"strings"
	"unicode"
	"unicode/utf8"
)

type registrationConfig struct {
	policy    storage.RegistrationPolicy
	gm, debug map[string]bool
}

func registrationPolicy(values map[string]string) storage.RegistrationPolicy {
	setting := func(key string, fallback, limit int) int {
		v, ok := values["register_"+key]
		if !ok {
			return fallback
		}
		if len(v) > 6 {
			return -1
		}
		n, err := strconv.ParseUint(v, 10, 32)
		if err != nil || n > uint64(limit) {
			return -1
		}
		return int(n)
	}
	interval, limit := setting("interval", 60, 86400), setting("limit", 5, 10000)
	return storage.RegistrationPolicy{Enabled: setting("enable", 0, 1) == 1 && interval >= 0 && limit > 0 && setting("trial", 8, 8) == 8, Interval: interval, Limit: limit}
}
func registrationSettings(cfg settings) registrationConfig {
	c := registrationConfig{policy: registrationPolicy(cfg.setup.Text), gm: map[string]bool{}, debug: map[string]bool{}}
	if cfg.data != nil {
		for _, line := range strings.Split(cfg.data.Raw("debuggerfile"), "\n") {
			if line != "" && line[0] != '#' {
				c.debug[strings.TrimSuffix(line, "\r")] = true
			}
		}
	}
	raw, err := os.ReadFile("data/gmset.txt")
	if err == nil {
		for _, line := range strings.Split(string(raw), "\n") {
			line = strings.TrimSuffix(line, "\r")
			if line == "" {
				continue
			}
			if len(line) >= 32 || strings.IndexFunc(line, func(r rune) bool { return r <= 32 || r == 127 || r == ',' }) >= 0 {
				clear(c.gm)
				break
			}
			c.gm[strings.ToLower(line)] = true
		}
	}
	return c
}
func registrationReply(submit bool, p storage.RegistrationPolicy, r storage.RegistrationResult) []byte {
	op := "RegisterInfoResult"
	if submit {
		op = "RegisterAccountResult"
	}
	enabled := 0
	if p.Enabled {
		enabled = 1
	} else {
		p.Interval = 0
		p.Limit = 0
	}
	return []byte(fmt.Sprintf("%s %s %d %d %d %d %d \n", op, r.Status, enabled, p.Interval, p.Limit, r.Remaining, r.Wait))
}
func (c registrationConfig) parse(line string) (name, password, reason string) {
	f := protocol.Fields(line, false)
	if len(f) > 0 && f[len(f)-1] == "" {
		f = f[:len(f)-1]
	}
	if len(f) == 1 && f[0] == "RegisterInfo" {
		return "", "", ""
	}
	if len(f) != 3 || f[0] != "RegisterAccount" || len(f[1]) < 4 || len(f[1]) > 16 {
		return "", "", "invalid"
	}
	for _, r := range f[1] {
		if !(r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' || r == '_') {
			return "", "", "invalid"
		}
	}
	pass := protocol.Unescape(f[2])
	if len(pass) < 6 || len(pass) > 15 || !utf8.ValidString(pass) || strings.IndexFunc(pass, func(r rune) bool { return unicode.IsSpace(r) || unicode.IsControl(r) }) >= 0 {
		return "", "", "invalid"
	}
	if c.gm[strings.ToLower(f[1])] || c.debug[f[1]] {
		return "", "", "duplicate"
	}
	return f[1], pass, ""
}
func (s *server) register(p *link, line []byte) (outcome, []byte) {
	e := p.entry
	if e.Closing || e.Phase() != session.Connected || p.ip == "" {
		return failed, nil
	}
	submit := strings.HasPrefix(string(line), "RegisterAccount ")
	reject := func(status string) (outcome, []byte) {
		return handled, registrationReply(submit, storage.RegistrationPolicy{}, storage.RegistrationResult{Status: status})
	}
	name, password, reason := s.registration.parse(string(line))
	if reason != "" {
		return reject(reason)
	}
	if e.Busy || s.saves == nil {
		return reject("busy")
	}
	kind := jobREGISTER_INFO
	if submit {
		kind = jobREGISTER
	}
	ip, id, policy, db := p.ip, e.ID, s.registration.policy, s.cfg.store
	var result storage.RegistrationResult
	job := orderedJob{kind: kind, ip: ip, key: character.Key{Account: character.AccountID(name)}, work: func(ctx context.Context) error {
		result = db.Registration(ctx, policy, ip, name, password)
		return nil
	}, done: func(err error) {
		if s.table.Find(id) != e || s.links[id.Slot] != p || e.Closing || e.Phase() != session.Connected {
			return
		}
		if err != nil {
			result = storage.RegistrationResult{Status: "error"}
		}
		b, err := p.stream.Encode(registrationReply(submit, policy, result), s.dict, false)
		if err != nil || !p.peer.Queue(b) {
			e.Closing = true
		}
	}}
	if s.saves.queue.submit(job) == nil {
		return reject("busy")
	}
	return handled, nil
}
