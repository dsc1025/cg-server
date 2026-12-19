package app

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"

	"github.com/dsc1025/cg-server/internal/storage"
)

type guildStore interface {
	DissolveGuild(context.Context, storage.Review, character.Key) (storage.Review, error)
	CheckGuildReview(context.Context, storage.Review) (int32, error)
	FinishReview(context.Context, storage.Review) (int32, error)
	ChangeGuild(context.Context, storage.GuildChange) error
	GetGuild(context.Context, int32, int32) (string, int, error)
	CreateGuild(context.Context, storage.GuildRequest) (int32, error)
}

func (s *server) guildDisplay(v *player) {
	a := &v.login.State
	v.guildName, v.guildTitle = "", ""
	g := s.guilds[a.GuildID]
	if g == nil {
		return
	}
	for _, m := range g.Members {
		if m.Key == v.lock.Key && m.Sequence == a.Sequence {
			v.guildName = g.Name
			if m.Title >= 0 && int(m.Title) < len(g.Titles) {
				v.guildTitle = g.Titles[m.Title]
			}
			return
		}
	}
}

func (c *gmCall) getGuild() string {
	s, p, v := c.s, c.p, c.v
	id := v.login.State.GuildID
	if c.args != "" {
		n, ok := gmNumber(c.args)
		if !ok {
			return c.fail("invalid guild ID")
		}
		id = n
	}
	if id < 0 {
		return c.fail("not in a guild")
	}
	db := s.guildDB
	if db == nil || s.saves == nil || s.saves.queue == nil {
		return c.fail("guild queue unavailable")
	}
	server := s.cfg.setup.Numbers["servernumber"]
	c.target = fmt.Sprintf("guild=%d server=%d", id, server)
	var leader string
	var count int
	job := s.saves.queue.submit(orderedJob{kind: jobGET_GUILD, key: v.lock.Key, work: func(ctx context.Context) error {
		var err error
		leader, count, err = db.GetGuild(ctx, id, server)
		return err
	}, done: func(err error) {
		if s.observer(p) != v {
			return
		}
		msg := fmt.Sprintf("Guild ID=%d Leader=%s Members=%d", id, leader, count)
		if errors.Is(err, sql.ErrNoRows) {
			msg = "Guild or leader not found on this server."
		} else if err != nil {
			msg = "Guild lookup failed."
		}
		s.sendSelection(p, []byte(textPacket("Zd", msg)))
	}})
	if job == nil {
		return c.fail("guild queue unavailable")
	}
	c.result = "queued"
	return textPacket("Zd", c.result)
}

func (c *gmCall) createGuild() string {
	s, v, p := c.s, c.v, c.p
	name, rest, _ := strings.Cut(c.args, " ")
	room, _, _ := strings.Cut(strings.TrimLeft(rest, " "), " ")
	if name == "" || room == "" {
		id := int32(1842)
		if name != "" {
			id++
		}
		if msg := s.cfg.messages[id]; msg != "" {
			c.result = "invalid arguments"
			return textPacket("Zd", msg)
		}
		return c.invalid()
	}
	if len(name) >= 32 || len(room) >= 32 {
		return c.fail("guild or room name too long")
	}
	a := &v.login.State
	if a.GuildID != -1 || v.guildWrite != nil {
		return c.fail("already in a guild")
	}
	db := s.guildDB
	limit := s.cfg.setup.Numbers["guildnum"]
	if db == nil || s.guilds == nil || s.saves == nil || s.saves.queue == nil || limit <= 0 {
		return c.fail("guild creation unavailable")
	}
	key, sid := v.lock.Key, p.entry.ID
	now := int32(c.q.now.Unix())
	req := storage.GuildRequest{Leader: key, Server: s.cfg.setup.Numbers["servernumber"], Limit: limit, Sequence: 1, Created: now, LastAccess: now, Name: name, Room: room}
	req.Titles[0], req.Permissions[0] = loginText(s.cfg.messages[1428], 31), 31
	for i := 1; i < 32; i++ {
		req.Titles[i] = loginText(fmt.Sprintf("%s%2d", s.cfg.messages[1429], i), 31)
		req.Permissions[i] = 64
	}
	leader := storage.GuildMember{Key: key, Level: a.Level, Image: a.FaceImageNumber, Sequence: req.Sequence, Name: a.Name, OwnTitle: a.OwnTitle}
	var id int32
	var job *pendingJob
	job = s.saves.queue.submit(orderedJob{kind: jobCREATE_GUILD, key: key, work: func(ctx context.Context) error {
		var err error
		id, err = db.CreateGuild(ctx, req)
		return err
	}, done: func(err error) {
		if v.guildWrite != job {
			return
		}
		v.guildWrite = nil
		status := "creation failed"
		if err == nil && id >= 0 {
			status = "created"
			if s.guilds[id] != nil {
				status = "created in database; online registration failed"
			} else {
				s.guilds[id] = &storage.Guild{GuildRequest: req, ID: id, Mark: -1, Members: []storage.GuildMember{leader}}
			}
			if snap, ok := s.saves.pending[sid]; ok {
				s.saves.pending[sid] = snap.WithGuildLeader(key, id, req.Sequence)
			}
			if s.saves.players[sid] == v && v.lock.Key == key {
				a := &v.login.State
				if a.GuildID == -1 || a.GuildID == id {
					a.GuildID, a.TitleID, a.Sequence = id, 0, req.Sequence
					a.MonsterCloseness, a.SortType = [3]int32{}, 0
					s.guildDisplay(v)
					if s.observer(p) == v {
						p.recipient.Guild = id
						s.guildPresence(v, true, c.q.now)
						s.sendSelection(p, []byte(s.guildPackets(v)))
						s.contactPresence(v, true)
					}
				} else {
					status = "created in database; online leader has another guild"
				}
			}
		}
		s.cfg.events.print("[GM] command=createGuild guild=%d result=%q", id, status)
		if s.observer(p) == v {
			s.sendSelection(p, []byte(textPacket("Zd", fmt.Sprintf("Guild %s: %s.", name, status))))
		}
	}})
	if job == nil {
		return c.fail("guild queue unavailable")
	}
	v.guildWrite = job
	c.result = "queued"
	return textPacket("Zd", "Guild creation queued.")
}
