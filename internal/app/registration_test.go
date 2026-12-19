package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"testing"
	"time"
)

func TestRegistrationDispatch(t *testing.T) {
	s, p, client := authServer(t, nil)
	s.cfg.store = &storage.Store{}
	s.registration.policy = storage.RegistrationPolicy{Enabled: false}
	client.SetReadDeadline(time.Now().Add(3 * time.Second))
	for _, tc := range []struct{ line, want string }{
		{"RegisterInfo \n", "RegisterInfoResult disabled 0 0 0 0 0 \n"},
		{"RegisterAccount alice secret \n", "RegisterAccountResult disabled 0 0 0 0 0 \n"},
	} {
		if status, reply := s.register(p, []byte(tc.line)); status != handled || len(reply) != 0 {
			t.Fatal(status, string(reply))
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		buf := make([]byte, len(tc.want))
		if _, err := io.ReadFull(client, buf); err != nil || string(buf) != tc.want {
			t.Fatal(string(buf), err)
		}
	}
	if status, reply := s.register(p, []byte("RegisterAccount x \n")); status != handled || string(reply) != "RegisterAccountResult invalid 0 0 0 0 0 \n" || len(s.saves.queue.pending) != 0 {
		t.Fatal("malformed", status, string(reply))
	}
	if !p.entry.BeginAuth("alice") {
		t.Fatal("phase")
	}
	if status, reply := s.register(p, []byte("RegisterInfo \n")); status != failed || len(reply) != 0 || len(s.saves.queue.pending) != 0 {
		t.Fatal("late registration", status, string(reply))
	}
}

func TestRegistrationWireFields(t *testing.T) {
	c := registrationConfig{debug: []string{"Debug"}}
	for line, want := range map[string]string{"RegisterInfo \n": "", "RegisterAccount abc_ 密码 \n": "", "RegisterAccount abcd aa\\Saaa \n": "invalid", "RegisterAccount abcd 12345 \n": "invalid", "RegisterAccount ROOT 123456 \n": "", "RegisterAccount Debug 123456 \n": "duplicate", "RegisterInfo x \n": "invalid", "RegisterAccount abc- 123456 \n": "invalid"} {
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
