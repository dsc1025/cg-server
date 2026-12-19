package app

import (
	"context"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/storage"
)

type guildProbe struct {
	dissolves, checks, finishes int
	reviewStatus                int32
	reviewErr                   error
	changes                     []storage.GuildChange
	requests                    []storage.GuildRequest
	lookup                      [2]int32
	failure                     error
}

func (db *guildProbe) DissolveGuild(ctx context.Context, r storage.Review, key character.Key) (storage.Review, error) {
	db.dissolves++
	r.Operation = 11
	return r, db.failure
}
func (db *guildProbe) CheckGuildReview(ctx context.Context, r storage.Review) (int32, error) {
	db.checks++
	return db.reviewStatus, db.reviewErr
}
func (db *guildProbe) FinishReview(ctx context.Context, r storage.Review) (int32, error) {
	db.finishes++
	return r.Status, nil
}

func (db *guildProbe) ChangeGuild(ctx context.Context, c storage.GuildChange) error {
	db.changes = append(db.changes, c)
	return db.failure
}

func (db *guildProbe) CreateGuild(ctx context.Context, r storage.GuildRequest) (int32, error) {
	db.requests = append(db.requests, r)
	return 10000 + int32(len(db.requests)), db.failure
}
func (db *guildProbe) GetGuild(ctx context.Context, id, server int32) (string, int, error) {
	db.lookup = [2]int32{id, server}
	return "leader", 1, nil
}
func setGuildProbe(s *server, db *guildProbe) {
	s.guildDB = db
	s.guilds = storage.GuildRegistry{}
	s.cfg.setup.Numbers = map[string]int32{"servernumber": 1, "guildnum": 100}
	s.cfg.messages = map[int32]string{1428: "族长", 1429: "成员"}
}

func TestGuildCommands(t *testing.T) {
	s, v, send := gmFixture(t)
	db := new(guildProbe)
	setGuildProbe(s, db)
	q := testOrdered(t, 5)
	s.saves.queue = q
	v.login.State.GuildID = -1
	if !strings.Contains(send("[createGuild family room]"), "queued") {
		t.Fatal("create")
	}
	job := v.guildWrite
	if job == nil || strings.Contains(send("[createGuild family room]"), "queued") {
		t.Fatal("duplicate request")
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	q.complete(job, nil)
	job.job.done(nil)
	g := s.guilds[10001]
	if len(db.requests) != 1 || g == nil || len(g.Members) != 1 || g.Leader != v.lock.Key || g.Members[0].Key != g.Leader || g.Sequence != 1 || g.Permissions[0] != 31 || g.Titles[1] != "成员 1" || g.Permissions[31] != 64 || v.guildTitle != "族长" || v.guildName != "family" || s.links[0].recipient.Guild != g.ID {
		t.Fatal("registration", g, v.guildTitle)
	}
	if !strings.Contains(send("[getGuild]"), "queued") {
		t.Fatal("lookup")
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	if db.lookup != [2]int32{10001, 1} {
		t.Fatal(db.lookup)
	}
}

type guildWriter struct {
	fakeWriter
	saved chan storage.Snapshot
}

func (w guildWriter) Save(_ context.Context, _ storage.Lock, s storage.Snapshot, _ storage.Limits) error {
	w.saved <- s
	return nil
}

func TestGuildDisconnectSnapshot(t *testing.T) {
	p, f := newPersistenceTest(t, 4)
	w := guildWriter{f, make(chan storage.Snapshot, 1)}
	p.db = w
	s := &server{saves: p, table: p.table}
	db := new(guildProbe)
	setGuildProbe(s, db)
	for i, name := range []string{"a", "b", "c"} {
		id, v := attachPlayer(t, p, name)
		v.login.State.GuildID, v.login.State.TitleID, v.login.State.Sequence = -1, -1, -1
		v.login.State.Gold = 123
		v.login.State.MonsterCloseness = [3]int32{1, 2, 3}
		if i == 2 {
			db.failure = storage.ErrConflict
		}
		c := gmCall{s: s, p: &link{entry: p.table.Find(id)}, v: v, args: "family room", q: request{now: time.Unix(20, 0)}}
		if !strings.Contains(c.createGuild(), "queued") || !p.checkpoint(id) || v.checkpoint != nil || !p.table.Disconnect(id, true) || p.save(id) || len(p.pending) != 1 {
			t.Fatal("pending disconnect", i)
		}
		v.login.State.Gold = 0
		drainUntil(t, p.queue, func() bool { return v.guildWrite == nil })
		if !p.save(id) {
			t.Fatal("save", i)
		}
		drainUntil(t, p.queue, func() bool { return len(p.queue.pending) == 0 })
		b := (<-w.saved).Copy()
		a, err := b.Main.Decode()
		if err != nil || a.Gold != 123 {
			t.Fatal("frozen snapshot", err, a.Gold)
		}
		if i == 2 {
			if a.GuildID != -1 || a.TitleID != -1 || a.Sequence != -1 || a.MonsterCloseness != [3]int32{1, 2, 3} {
				t.Fatal("failed creation changed snapshot")
			}
			continue
		}
		if a.GuildID != 10001+int32(i) || a.TitleID != 0 || a.Sequence != 1 || a.MonsterCloseness != [3]int32{} || s.guilds[a.GuildID].Leader != (character.Key{Account: character.AccountID(name), Registration: 1}) {
			t.Fatal("leader snapshot", a.GuildID, a.TitleID, a.Sequence)
		}
	}
	if len(s.guilds) != 2 || s.guilds[10001].Name != s.guilds[10002].Name {
		t.Fatal("same-name guilds")
	}
}
