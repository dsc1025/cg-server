package app

import (
	"fmt"
	"io"
	"testing"
)

func TestGMDirectMail(t *testing.T) {
	s, clients := visibilityServer(t)
	p, b := s.links[0], s.links[1]
	v := s.observer(p)
	v.login.State.Debugger = 1
	send := func(cmd string) string { out, _ := s.gmCommand(p, v, request{}, cmd); return out }
	read := func(want string) {
		s.sendSelection(b, []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[1], buf); err != nil || string(buf) != want {
			t.Fatal(string(buf), want, err)
		}
	}
	if got := send("telcdkey b hello world"); got != textPacket("Zd", "telcdkey Ok") {
		t.Fatal(got)
	}
	read(textPacket("Zd", "hello world"))
	msg := fmt.Sprintf("systemmail b %d hi\\nagain", b.owner.Registration)
	done := textPacket("Zd", "GM command completed.")
	if got := send(msg); got != done {
		t.Fatal(got)
	}
	expected := textPacket("Zd", "hi") + textPacket("Zd", "again")
	read(expected)
	s.links[1] = nil
	if send("telcdkey b hello") != textPacket("Zd", "GM command failed: telcdkey Not Found.") || send(msg) != done || s.mailCount != 1 {
		t.Fatal("offline")
	}
	s.links[1] = b
	s.flushMail(b)
	s.flushMail(b)
	read(expected)
	if s.mailCount != 0 || send("systemmail b -1 x") == done || send("systemmail b 1 x y") == done {
		t.Fatal("invalid")
	}
}
