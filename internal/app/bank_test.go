package app

import (
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
	"testing"
	"time"
)

func TestBankPageWindow(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	v.login.State.MaxPoolItemHaveLimit = 40
	v.login.State.MaxPoolPetHaveLimit = 10
	r := router{handlers: map[string]handler{"bank_page": s.receiveBankPage, "bank_window": s.receiveBankWindow}}
	send := func(line string) []byte {
		t.Helper()
		status, reply := r.route(p.entry, p.owner, []byte(line), time.Unix(100, 0))
		if status != handled {
			t.Fatal(line, status)
		}
		return reply
	}
	object := int32(v.presence.Object.Number())
	if status, _ := s.bankEvent(p, "portalbankx"); status != unmatched || p.entry.HasWindow(object, 339) {
		t.Fatal("unrelated event")
	}
	if out := send(Numbers("rh", 100)); len(out) == 0 || v.bankPage != 1 || !p.entry.HasWindow(object, 339) {
		t.Fatal("last page")
	}
	p.entry.CloseWindow()
	if status, out := s.bankEvent(p, "portalbank"); status != handled || len(out) == 0 || v.bankPage != 1 || !p.entry.HasWindow(object, 339) {
		t.Fatal("portalbank")
	}
	if out := send(Numbers("rh", 0)); len(out) == 0 || v.bankPage != 0 {
		t.Fatal("first page")
	}
	confirm := "xD " + protocol.Number(40) + " " + protocol.Number(30) + " " + protocol.Number(339) + " " + protocol.Number(object) + " 0 G|10 \n"
	v.login.State.Gold = 100
	move := strings.Replace(confirm, "G|10", "I|8|9", 1)
	if out := send(move); len(out) == 0 || v.login.Items[9] == nil || !p.entry.HasWindow(object, 339) {
		t.Fatal("carried move closed bank")
	}
	if out := send(confirm); len(out) == 0 || v.login.State.Gold != 90 || v.login.State.PoolGold != 10 {
		t.Fatal("gold deposit")
	}
	p.entry.ChangeScene(session.Scene{Floor: 2})
	if out := send(confirm); len(out) != 0 || v.login.State.Gold != 90 || v.login.State.PoolGold != 10 || p.entry.HasWindow(object, 339) {
		t.Fatal("old scene")
	}
}

func TestBankArguments(t *testing.T) {
	if op, args, ok := bankArgs("I|8|100", false); !ok || op != 'I' || args[2] != -1 {
		t.Fatal(op, args, ok)
	}
	for _, raw := range []string{"", "1|2", "0|0|0|0|0|0", "1|2|3|4|5|2147483648"} {
		if _, _, ok := bankArgs(raw, true); ok {
			t.Fatal(raw)
		}
	}
}
