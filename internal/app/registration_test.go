package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
)

func TestRegistrationWireFields(t *testing.T) {
	c := registrationConfig{gm: map[string]bool{"root": true}, debug: map[string]bool{"Debug": true}}
	for line, want := range map[string]string{"RegisterInfo \n": "", "RegisterAccount abc_ 密码 \n": "", "RegisterAccount abcd aa\\Saaa \n": "invalid", "RegisterAccount abcd 12345 \n": "invalid", "RegisterAccount ROOT 123456 \n": "duplicate", "RegisterAccount Debug 123456 \n": "duplicate", "RegisterInfo x \n": "invalid", "RegisterAccount abc- 123456 \n": "invalid"} {
		if _, _, got := c.parse(line); got != want {
			t.Fatal(got, want)
		}
	}
	cfg := map[string]string{"register_enable": "1"}
	p := registrationPolicy(cfg)
	if string(registrationReply(true, p, storage.RegistrationResult{Status: "ok", Remaining: 4, Wait: 60})) != "RegisterAccountResult ok 1 60 5 4 60 \n" {
		t.Fatal(p)
	}
	for _, v := range []string{"-1", "10001", "", "0000001", "0", "+1"} {
		cfg["register_limit"] = v
		if registrationPolicy(cfg).Enabled {
			t.Fatal(v)
		}
	}
	if string(registrationReply(false, registrationPolicy(cfg), storage.RegistrationResult{Status: "disabled"})) != "RegisterInfoResult disabled 0 0 0 0 0 \n" {
		t.Fatal("disabled")
	}
}
func TestRegistrationOrdering(t *testing.T) {
	q := testOrdered(t, 5)
	gate := make(chan struct{})
	defer close(gate)
	add := func(ip, name string) *pendingJob {
		kind := jobREGISTER
		if name == "" {
			kind = jobREGISTER_INFO
		}
		return q.submit(orderedJob{kind: kind, ip: ip, key: character.Key{Account: character.AccountID(name)}, work: func(ctx context.Context) error {
			select {
			case <-ctx.Done():
			case <-gate:
			}
			return nil
		}})
	}
	a, b, c, d, e := add("ip1", "a"), add("ip1", "b"), add("ip2", "b"), add("ip2", ""), add("ip3", "c")
	if a.phase != running || b.phase != waiting || c.phase != waiting || d.phase != waiting || e.phase != running || add("ip4", "d") != nil {
		t.Fatal("registration ordering")
	}
}
