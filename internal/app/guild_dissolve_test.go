package app

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
)

func TestGuildDissolveDisconnectSnapshot(t *testing.T) {
	p, f := newPersistenceTest(t, 4)
	w := guildWriter{f, make(chan storage.Snapshot, 1)}
	p.db = w
	s := &server{saves: p, table: p.table}
	setGuildProbe(s, new(guildProbe))
	id, v := attachPlayer(t, p, "member")
	g := &storage.Guild{ID: 10001, Members: []storage.GuildMember{{Key: v.lock.Key, Title: 3, Sequence: 5}}}
	g.Server = 1
	g.Leader.Account = "leader"
	s.guilds[g.ID] = g
	a := &v.login.State
	a.GuildID, a.TitleID, a.Sequence, a.Gold = g.ID, 3, 5, 120
	a.MonsterCloseness[1] = 77
	if !s.beginDissolution(g, nil) || !p.table.Disconnect(id, true) || p.save(id) || len(p.pending) != 1 {
		t.Fatal("save barrier")
	}
	a.Gold = 0
	drainUntil(t, p.queue, func() bool { return v.guildWrite == nil })
	if !p.save(id) {
		t.Fatal("save")
	}
	drainUntil(t, p.queue, func() bool { return len(p.queue.pending) == 0 })
	b := (<-w.saved).Copy()
	saved, err := b.Main.Decode()
	if err != nil || saved.Gold != 120 || saved.GuildID != -1 || saved.Sequence != -1 || saved.TitleID != -1 || saved.MonsterCloseness[1] != 0 {
		t.Fatal("stale membership", err)
	}
}

func TestGuildDissolutionReview(t *testing.T) {
	s, g, db, send := guildFixture(t)
	g.Guardians[2] = storage.GuildGuardian{Active: true, Type: 1, Name: "火", Fields: [35]int32{0: 9}}
	s.syncGuildGuardians(g)
	slots := s.world.GuildGuardians[g.ID]
	if slots[2].Name != "火" || slots[2].DisplaySlot != 3 || slots[2].Type != 1 || slots[2].Fields[0] != 9 || !slots[2].Active {
		t.Fatal(slots)
	}
	q := s.saves.queue
	wait := func() { drainUntil(t, q, func() bool { return len(q.pending) == 0 }) }
	leader := s.observer(s.links[0])
	send(0, Numbers("nkda", g.ID+1))
	send(1, Numbers("nkda", g.ID))
	if len(q.pending) != 0 {
		t.Fatal("unauthorized")
	}
	db.failure = errors.New("rollback")
	send(0, Numbers("nkda", g.ID))
	send(0, Numbers("nkda", g.ID))
	if leader.guildWrite == nil || len(q.pending) != 1 {
		t.Fatal("missing barrier")
	}
	wait()
	if db.dissolves != 1 || s.guilds[g.ID] != g || leader.guildWrite != nil || leader.login.State.GuildID != g.ID {
		t.Fatal("rollback")
	}
	db.failure = nil
	send(0, Numbers("npzi", 40, 30))
	send(1, Numbers("xD", 41, 30, 389, -1, 1))
	wait()
	send(1, Numbers("XIsR", g.ID))
	wait()
	if db.dissolves != 2 || s.guilds[g.ID] != nil || leader.login.State.GuildID != -1 || len(s.reviewQueue) != 1 {
		t.Fatal("automatic dissolution")
	}
	if slots[2].Active || s.world.GuildGuardians[g.ID] != nil {
		t.Fatal("stale guardian")
	}
	for _, err := range []error{nil, errors.New("offline")} {
		db.reviewErr = err
		s.recheckGuildReviews()
		s.pollGuildReview()
		wait()
		if db.finishes != 0 || len(s.reviewQueue) != 0 || s.guildReviews[1010001].Operation != 11 {
			t.Fatal("inconclusive")
		}
	}
	db.reviewErr = nil
	db.reviewStatus = storage.ReviewMatched
	s.recheckGuildReviews()
	s.pollGuildReview()
	wait()
	if db.finishes != 1 || db.dissolves != 2 || s.guildReviews[1010001].Status != storage.ReviewMatched {
		t.Fatal("replay")
	}
	s.guilds[g.ID] = g
	s.loadGuildReviews([]storage.Review{{GlobalID: 1010001, Operation: 13}, {GlobalID: 1010001, Operation: 12}})
	s.pollGuildReview()
	wait()
	if r := s.guildReviews[1010001]; r.Operation != 13 || r.Status != storage.ReviewConflict || s.beginDissolution(g, nil) {
		t.Fatal(r)
	}
}
