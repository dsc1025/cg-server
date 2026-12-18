package app

import (
	"context"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/session"
	"io"
	"net"
	"os"
	"runtime"
	"slices"
	"time"
)

type link struct {
	login     loginIdentity
	ip        string
	remainder []byte
	eof       bool
	recipient game.Recipient
	batch     protocol.Batch
	entry     *session.Entry
	owner     character.Key
	peer      *network.Peer
	stream    protocol.Stream
}
type server struct {
	lastEffectSecond int64
	guildTimeActive  bool
	world            *game.World
	draining         bool
	luckRoll         func() uint32
	itemRoll         func(int, int) int
	registration     registrationConfig
	saves            *persistence
	policy           session.Policy
	cfg              settings
	socket           *network.Listener
	table            *session.Table
	links            map[int]*link
	slots            []int
	dict             []byte
	upstream         *upstream
	route            router
}

func runServer(ctx context.Context, cfg settings, c network.Config, out io.Writer) error {
	l, err := network.Listen(ctx, c)
	if err != nil {
		return fmt.Errorf("listen: %w", err)
	}
	defer l.Close()
	s := server{cfg: cfg, socket: l, table: session.NewTable(c.Slots, cfg.setup.Text["extraipaddress"], cfg.setup.Numbers["allowerrornum"]), links: make(map[int]*link)}
	s.registration = registrationSettings(cfg)
	v := cfg.setup.Numbers
	s.policy = session.Policy{Interval: uint32(v["fctime"]), Count: uint32(v["fccount"]), Wait: uint32(v["fcwait"]), KickFast: v["unfairuserdown"] == 1, KickMacro: v["macrouserdown"] == 1}
	s.route.onlineElsewhere = s.table.OnlineElsewhere
	s.route.handlers = reports(s.policy, cfg.messages[1382], nil)
	defer func() {
		for _, p := range s.links {
			p.peer.Close()
		}
		for _, p := range s.links {
			p.peer.Wait()
		}
	}()
	if file, e := os.Open("dict_s2c.txt"); e == nil {
		s.dict, _ = io.ReadAll(io.LimitReader(file, protocol.DictionaryLimit))
		file.Close()
	}
	steps := map[game.Phase]game.Step{game.Accept: s.accept, game.Connections: s.step}
	if cfg.store != nil {
		if err := s.initWorld(); err != nil {
			return err
		}
		epoch := time.Now()
		rng := random.New(random.Seed(epoch.UnixNano(), time.Since(epoch).Nanoseconds(), os.Getpid()))
		s.luckRoll = rng.Selection.Next
		s.route.handlers["warp_event"] = s.receiveWarp
		s.route.handlers["walk"] = s.receiveWalk
		s.route.handlers["client_flags"] = s.clientFlags
		s.route.handlers["map"] = s.mapRequest
		s.route.handlers["select"] = s.selectCharacter(cfg.store, s.enter)
		s.route.handlers["logout"] = reports(s.policy, cfg.messages[1382], s.logout)["logout"]
		s.itemRoll = func(a, b int) int { return int(rng.Battle.Between(int32(a), int32(b))) }
		s.route.handlers["list"] = s.listCharacters(cfg.store)
		s.route.handlers["delete"] = s.deleteCharacter(cfg.store.DeleteCharacter)
		s.route.handlers["creation"] = s.createCharacter(cfg.store)
		s.route.handlers["authenticate"] = s.authentication(cfg.store.Login)
		workerCtx, stopWorkers := context.WithCancel(context.WithoutCancel(ctx))
		q, err := newOrdered(workerCtx, 4, int(v["dbquenum"]))
		if err != nil {
			stopWorkers()
			return err
		}
		defer func() {
			stopWorkers()
			q.pool.Stop()
			<-q.pool.Done()
			for q.collect() > 0 {
			}
		}()
		s.saves = &persistence{leaving: s.removePlayer, returned: s.returnToSelection, db: cfg.store, table: s.table, queue: q, players: make(map[session.ID]*player)}
		steps[game.Walk] = s.tickWalk
		steps[game.Results] = s.saves.results
	}
	loop, e := game.NewLoop(time.Now(), 0, steps)
	if e != nil {
		return e
	}
	if _, err = fmt.Fprintf(out, "cg-server %s/%s (%s) listening on %s\n", runtime.GOOS, runtime.GOARCH, runtime.Version(), l.Address()); err != nil {
		return err
	}
	delay := max(time.Millisecond, cfg.runtime.Idle)
	ticker := time.NewTicker(delay)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			s.draining = true
			loop.Drain()
			if s.saves != nil {
				deadline, cancel := context.WithTimeout(context.Background(), 10*time.Second)
				defer cancel()
				if err := s.saves.drain(deadline); err != nil {
					return err
				}
			}
			if cfg.data != nil {
				return cfg.data.FlushRuntime(cfg.sources())
			}
			return nil
		case err := <-l.Failed():
			return err
		case now := <-ticker.C:
			if e := loop.Step(now); e != nil {
				return e
			}
		}
	}
}
func (s *server) accept(t game.Tick) error {
	select {
	case conn := <-s.socket.Upstream():
		s.attach(conn, true, t.Wall)
	default:
	}
	for range 16 {
		select {
		case conn := <-s.socket.Incoming():
			s.attach(conn, false, t.Wall)
		default:
			return nil
		}
	}
	return nil
}
func (s *server) attach(conn net.Conn, up bool, now time.Time) {
	host, _, _ := net.SplitHostPort(conn.RemoteAddr().String())
	e := s.table.Attach(host, uint32(now.Unix()), up)
	if e == nil {
		conn.Close()
		if up {
			s.socket.Disconnected()
		}
		return
	}
	p := &link{ip: host, recipient: game.Recipient{ID: e.ID, Team: -1, Guild: -1, Battle: -1}, entry: e, peer: network.Open(conn), stream: protocol.Stream{Upstream: up}}
	s.links[e.ID.Slot] = p
	index, _ := slices.BinarySearch(s.slots, e.ID.Slot)
	s.slots = slices.Insert(s.slots, index, e.ID.Slot)
	if up {
		s.upstream = &upstream{id: e.ID, locked: s.table.Locked}
		c := s.cfg.setup
		if !p.peer.Queue(s.upstream.login(c.Text["gameservname"], c.Text["acpasswd"], c.Numbers["servernumber"])) {
			p.peer.Close()
		}
	}
}
func (s *server) step(t game.Tick) error {
	s.refreshEffects(t.Wall)
	for _, slot := range s.slots {
		p := s.links[slot]
		if s.advance(p, t.Wall) {
			continue
		}
		p.peer.Close()
		s.table.Disconnect(p.entry.ID, p.peer.ReadFailed() || p.entry.Expired(uint32(t.Wall.Unix())))
		if s.saves != nil && p.entry.Phase() == session.Saving {
			s.saves.save(p.entry.ID)
		}
		delete(s.links, slot)
		if p.entry.Upstream {
			s.upstream = nil
			s.socket.Disconnected()
		}
	}
	s.slots = slices.DeleteFunc(s.slots, func(slot int) bool { return s.links[slot] == nil })
	return nil
}
func (s *server) advance(p *link, now time.Time) bool {
	e := p.entry
	if !e.Allowed() || e.Closing {
		return false
	}
	select {
	case <-p.peer.Closed():
		return false
	default:
	}
	if len(p.remainder) == 0 && !p.eof && p.stream.Available() > 0 {
		select {
		case data, ok := <-p.peer.Input():
			p.eof = !ok
			p.remainder = data
			if ok {
				e.Last = uint32(now.Unix())
			}
		default:
		}
	}
	if len(p.remainder) > 0 {
		n := min(len(p.remainder), p.stream.Available())
		if err := p.stream.Append(p.remainder[:n]); err != nil {
			return false
		}
		p.remainder = p.remainder[n:]
	}
	if e.Expired(uint32(now.Unix())) {
		return false
	}
	if p.eof && p.stream.Buffered() == 0 {
		return p.peer.Pending() > 0
	}
	budget := 1
	if e.Upstream {
		budget += max(0, int(s.cfg.setup.Numbers["saacreadnum"]))
	}
	for range budget {
		line, err := p.stream.Next()
		if err != nil {
			return false
		}
		if line == nil {
			if p.eof {
				return p.peer.Pending() > 0
			}
			break
		}
		var status outcome
		var reply []byte
		if e.Upstream {
			status, reply = s.upstream.receive(e.ID, line)
		} else if p.stream.Registration() {
			status, reply = s.register(p, line)
		} else {
			status, reply = s.route.route(e, p.owner, line, now)
		}
		if status != handled && !e.Reject() {
			return false
		}
		if len(reply) > 0 {
			b, err := p.stream.Encode(reply, s.dict, e.Phase() == session.Selecting)
			if err != nil || !p.peer.Queue(b) {
				return false
			}
		}
	}
	e.Poll(s.policy, uint32(now.Unix()))
	return !e.Closing && p.batch.Flush(func(raw []byte) bool {
		b, err := p.stream.Encode(raw, s.dict, false)
		return err == nil && p.peer.Queue(b)
	})
}

func (s *server) initWorld() error {
	n := s.cfg.setup.Numbers
	var err error
	s.world, err = game.NewWorld(s.cfg.data, game.Capacity{Connections: int(n["fdnum"]), Dummies: int(n["dummynum"]), Pets: int(n["petnum"]), NPCs: int(n["othercharnum"]), Objects: int(n["objnum"]), Items: int(n["itemnum"]), Battles: int(n["battlenum"]), Dungeons: int(n["autodungeonnum"]), MapJobs: int(n["mapjobnum"])})
	return err
}
