package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/game"
)

func TestGMCheckConnectionAndReverseReference(t *testing.T) {
	s, _, send := gmFixture(t)
	path := filepath.Join(t.TempDir(), "syscheck.log")
	s.cfg.setup.Text = map[string]string{"checksyslogfile": path}
	q := s.links[1]
	old := q.peer
	defer func() { q.peer = old }()
	q.peer = s.links[0].peer
	if got := send("[checksys]"); got != textPacket("Zd", "checksys: 1 errors. Details: "+path) {
		t.Fatal(got)
	}
	data, err := os.ReadFile(path)
	if err != nil || !strings.Contains(string(data), "duplicate player connection: characters=") {
		t.Fatal(err, string(data))
	}
	q.peer = old
	u := s.observer(q)
	if !s.world.Objects.Remove(u.presence.Object) {
		t.Fatal("remove")
	}
	if got := send("[checksys]"); got != textPacket("Zd", "checksys: 1 errors. Details: "+path) {
		t.Fatal(got)
	}
	data, err = os.ReadFile(path)
	if err != nil || !strings.Contains(string(data), "invalid character object: character=") || strings.Contains(string(data), "duplicate player connection") {
		t.Fatal(err, string(data))
	}
}

func TestGMCheckSystem(t *testing.T) {
	s, _, send := gmAssetFixture(t)
	s.cfg.setup.Text = map[string]string{}
	if got := send("[checksys]"); got != textPacket("Zd", "GM command failed: checksyslogfile unavailable.") {
		t.Fatal(got)
	}
	dir := t.TempDir()
	s.cfg.setup.Text["checksyslogfile"] = dir
	if got := send("[checksys]"); got != textPacket("Zd", "GM command failed: cannot open checksys log.") {
		t.Fatal(got)
	}
	path := filepath.Join(dir, "syscheck.log")
	s.cfg.setup.Text["checksyslogfile"] = path
	if got := send("[checksys]"); got != textPacket("Zd", "checksys: 0 errors. Details: "+path) {
		t.Fatal(got)
	}
	for _, pair := range [][2]int32{{1, 999}, {2, 999}, {3, 0}} {
		if _, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{pair[0], pair[1], 0, 40, 30, 1}}); !ok {
			t.Fatal("fixture")
		}
	}
	if got := send("[checksys]"); got != textPacket("Zd", "checksys: 3 errors. Details: "+path) {
		t.Fatal(got)
	}
	data, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	for _, want := range []string{"missing character", "missing item", "invalid ground gold", "errors=3"} {
		if !strings.Contains(string(data), want) {
			t.Fatal(string(data))
		}
	}
}
