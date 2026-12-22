package app

import (
	"bufio"
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
	"time"
)

func TestShortcutEligibility(t *testing.T) {
	s, v, _ := cardFixture(t, "ITEM_useTimecard")
	item := v.login.Items[8]
	check := func(name string, want bool) {
		t.Helper()
		if s.canBindShortcut(v, item, 100) != want {
			t.Fatal(name)
		}
	}
	check("field item", true)
	item.Fields[68], item.Fields[69] = 1, 99
	check("expired", false)
	item.Fields[68], item.Fields[6] = 0, 2
	check("battle only", false)
	item.Fields[6], item.Text[7] = 1, ""
	check("no action", false)
	item.Text[7] = "IuPE"
	check("invalid periodic effect", false)
	item.Fields[45] = 22
	check("periodic effect", true)
	item.Text[7] = "IuIT"
	check("wrong incense type", false)
	item.Fields[45] = 8
	check("inverse incense", true)
	item.Text[7] = "ITEM_useSeal"
	check("passive handler", false)
	item.Text[7], item.Text[3] = "IuRc", ""
	check("invalid recovery", false)
	item.Text[3] = "LP100"
	check("recovery", true)
	item.Text[7] = "ChIt"
	check("invalid exchange", false)
	item.Text[3] = "1:234"
	check("exchange", true)
	item.Fields[3], item.Fields[11] = 2, 2
	v.login.Status.LevelLimit = 9
	check("level too low", false)
	item.Fields[6], v.login.Status.LevelLimit = 0, 10
	check("equipment", true)
	item.Fields[45], v.login.State.JobAncestry = 10, 0
	check("wrong profession", false)
}

func TestShortcutPageAndReplies(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.inventoryPage = 1
	v.login.State.ItemLimit = 48
	v.login.Items = make([]*character.Item, 48)
	v.shortcuts.items = storage.Shortcuts{-1, 50, -1}
	for i := 0; i < 3; i++ {
		v.login.Items[28+i] = &character.Item{
			Fields: [79]int32{0: int32(123+i), 3: 30, 6: 1, 63: 1},
			Text:   [13]string{7: "IuFT"},
		}
	}
	r := gameplayRouter(s)
	q := testOrdered(t, 4)
	s.saves.queue = q
	r.handlers["shortcut"] = s.shortcutHandler(func(_ context.Context, _ storage.Lock, slot, id int32) error {
		if slot == 1 || id != 123+slot {
			return storage.ErrConflict
		}
		return nil
	}, nil)
	for i := range 3 {
		line := Numbers("HKSet", int32(i), int32(8+i), int32(123+i))
		result, out := r.route(p.entry, p.owner, []byte(line), time.Now())
		if result != handled || len(out) != 0 {
			t.Fatal(line, result, string(out))
		}
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	reader := bufio.NewReader(clients[0])
	for _, want := range []string{
		Numbers("HKSync", 0, shortcutOK, 123, -1, 50, -1, -1, -1),
		Numbers("HKSync", 1, shortcutFailed, 123, -1, 50, -1, -1, -1),
		Numbers("HKSync", 2, shortcutOK, 123, -1, 50, -1, 125, -1),
	} {
		if got, err := reader.ReadString('\n'); err != nil || got != want {
			t.Fatal(got, want, err)
		}
	}
}

func TestShortcut(t *testing.T) {
	s, v, _ := cardFixture(t, "ITEM_useTimecard")
	p := s.links[0]
	r := gameplayRouter(s)
	q := testOrdered(t, 4)
	s.saves.queue = q
	v.shortcuts.items = storage.Shortcuts{-1, -1, -1}
	s.cfg.data.Items = &resource.Items{Index: map[int32]int{123: 0}, Templates: []resource.Template{{Fields: [79]int32{1: 77}}}}
	var writes []int32
	r.handlers["shortcut"] = s.shortcutHandler(func(_ context.Context, lock storage.Lock, slot, id int32) error {
		if lock != v.lock || slot != 1 {
			return storage.ErrConflict
		}
		writes = append(writes, id)
		if len(writes) == 2 {
			return storage.ErrConflict
		}
		return nil
	}, nil)
	send := func(line string) string {
		t.Helper()
		status, out := r.route(p.entry, p.owner, []byte(line+" \n"), time.Now())
		if status != handled {
			t.Fatal(line, status)
		}
		return string(out)
	}
	for _, line := range []string{"HKSet 3 8 1Z", "HKSet 1 8 1Y", "HKSet 1 9 1Z", "HKSet 1 -1 0", "HKSet 1 8", "HKSet ? -1 -1", "HKSet 1 8 0001Z"} {
		if send(line) == "" || len(q.pending) != 0 {
			t.Fatal(line)
		}
	}
	v.login.Items[8].Fields[63] = 0
	if send("HKSet 1 8 1Z") != Numbers("HKSync", 1, shortcutInvalid, -1, -1, -1, -1, -1, -1) || len(q.pending) != 0 {
		t.Fatal("unidentified")
	}
	v.login.Items[8].Fields[63] = 1
	if send("HKSet 1 -1 -1") != Numbers("HKSync", 1, shortcutOK, -1, -1, -1, -1, -1, -1) || len(q.pending) != 0 {
		t.Fatal("duplicate clear")
	}
	if send("HKSet 1 8 1Z") != "" || v.shortcuts.items[1] != -1 || send("HKSet 1 -1 -1") != Numbers("HKSync", 1, shortcutBusy, -1, -1, -1, -1, -1, -1) {
		t.Fatal("pending")
	}
	if send("HKGet") != Numbers("HKSync", -1, shortcutBusy, -1, -1, -1, -1, -1, -1) {
		t.Fatal("pending sync")
	}
	drain := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
	drain()
	if send("HKGet") != "HKSync -1 0 -1 -1 1Z 1f -1 -1 \n" || send("HKSet 1 8 1Z") != "HKSync 1 0 -1 -1 1Z 1f -1 -1 \n" || len(q.pending) != 0 {
		t.Fatal(v.shortcuts.items)
	}
	for _, want := range []int32{123, -1} {
		if send("HKSet 1 -1 -1") != "" {
			t.Fatal("clear")
		}
		drain()
		if v.shortcuts.items[1] != want || v.shortcuts.pending[1] {
			t.Fatal(v.shortcuts.items)
		}
	}
	if send("HKSet 1 8 1Z") != "" {
		t.Fatal("rebind")
	}
	delete(s.saves.players, p.entry.ID)
	drain()
	if v.shortcuts.items[1] != -1 || len(writes) != 4 || writes[0] != 123 || writes[2] != -1 {
		t.Fatal(v.shortcuts.items, writes)
	}
}

func TestShortcutUncertain(t *testing.T) {
	for _, mode := range []string{"committed", "rolled back", "read failed"} {
		t.Run(mode, func(t *testing.T) {
			s, v, _ := cardFixture(t, "ITEM_useTimecard")
			p := s.links[0]
			r := gameplayRouter(s)
			q := testOrdered(t, 4)
			s.saves.queue = q
			v.shortcuts.items = storage.Shortcuts{-1, -1, -1}
			writes, reads := 0, 0
			r.handlers["shortcut"] = s.shortcutHandler(func(context.Context, storage.Lock, int32, int32) error {
				writes++
				return storage.ErrUncertain
			}, func(context.Context, storage.Lock) (storage.Shortcuts, error) {
				reads++
				if mode == "read failed" && reads <= 2 {
					return storage.Shortcuts{}, storage.ErrUncertain
				}
				if mode == "rolled back" {
					return storage.Shortcuts{-1, -1, -1}, nil
				}
				return storage.Shortcuts{123, -1, -1}, nil
			})
			send := func(line string) string {
				t.Helper()
				result, out := r.route(p.entry, p.owner, []byte(line+" \n"), time.Now())
				if result != handled {
					t.Fatal(line, result)
				}
				return string(out)
			}
			if send("HKSet 0 8 1Z") != "" {
				t.Fatal("set")
			}
			saved := false
			q.submit(orderedJob{kind: jobSAVE, key: v.lock.Key, work: func(context.Context) error { return nil }, done: func(err error) { saved = err == nil }})
			drain := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
			drain()
			if !saved || v.shortcuts.pending[0] || reads != 1 || writes != 1 {
				t.Fatal(saved, reads, writes)
			}
			if mode == "read failed" {
				if !v.shortcuts.stale || send("HKSet 0 -1 -1") != Numbers("HKSync", 0, shortcutUnknown, -1, -1, -1, -1, -1, -1) {
					t.Fatal("unverified shortcut")
				}
				for attempt := 0; attempt < 2; attempt++ {
					if send("HKGet") != "" || !v.shortcuts.reading {
						t.Fatal("refresh")
					}
					drain()
					if v.shortcuts.stale != (attempt == 0) {
						t.Fatal("unexpected recovery state", attempt)
					}
				}
			}
			want := int32(123)
			if mode == "rolled back" {
				want = -1
			}
			if v.shortcuts.reading || v.shortcuts.stale || v.shortcuts.items[0] != want || writes != 1 {
				t.Fatal(v.shortcuts.items, writes)
			}
		})
	}
}
