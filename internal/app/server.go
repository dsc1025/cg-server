package app

import (
	"context"
	"errors"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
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
	stopped                                 bool
	petWatchErr, inventoryErr, itemWatchErr error
	watchTime                               int32
	houseChecked                            uint32
	gameOffset                              time.Duration
	roundOffset                             time.Duration
	guildReviews                            map[int32]storage.Review
	reviewQueue                             []storage.Review
	reviewRunning                           bool
	guildUpdates                            map[int32]*pendingJob
	guildSequences                          map[int32]int32
	guilds                                  storage.GuildRegistry
	guildDB                                 guildStore
	loginGate                               loginGateContext
	stalls                                  map[game.Cell]*player
	nextStall                               int32
	petMail                                 []petDelivery
	petLogEnabled                           bool
	petLogLastScan                          int64
	petMailCursor                           int32
	mailbox                                 map[character.Key][]pendingMail
	mailCount                               int
	ships                                   map[int32]*game.Ship
	gmStore                                 gmAccountStore
	petFactory                              character.PetFactory
	lastEffectSecond                        int64
	guildTimeActive                         bool
	world                                   *game.World
	wear                                    game.WearRules
	draining                                bool
	luckRoll                                func() uint32
	itemRoll                                func(int, int) int
	itemEncounter                           func(*link, int, time.Time)
	boxes                                   boxRuntime
	dungeonSlots                            *resource.DungeonSlots
	dungeonWorkers                          resource.DungeonWorkers
	dungeonBuilds                           [2]*resource.DungeonBuild
	dungeonExpiry                           []*resource.DungeonLifetime
	dungeonClock                            int
	registration                            registrationConfig
	saves                                   *persistence
	policy                                  session.Policy
	rescuePercent                           *int32
	morphMode                               int32
	macroThresholds                         [2]int32
	noCompress                              int32
	cfg                                     settings
	socket                                  *network.Listener
	table                                   *session.Table
	links                                   map[int]*link
	slots                                   []int
	dict                                    []byte
	upstream                                *upstream
	route                                   router
}

func runServer(ctx context.Context, cfg settings, c network.Config, out io.Writer) error {
	begin := time.Now()
	l, err := network.Listen(ctx, c)
	if err != nil {
		return fmt.Errorf("游戏端口监听失败：%w", err)
	}
	defer l.Close()
	cfg.events.print("[网络] 已监听 %s，连接槽位 %d，耗时 %s", l.Address(), c.Slots, elapsed(begin))
	if c.Upstream != "" {
		cfg.events.print("[上游] 正在连接 %s", c.Upstream)
	}
	s := server{cfg: cfg, socket: l, table: session.NewTable(c.Slots, cfg.setup.Text["extraipaddress"], cfg.setup.Numbers["allowerrornum"]), links: make(map[int]*link)}
	s.registration = registrationSettings(cfg)
	if s.registration.policy.Enabled {
		cfg.events.print("[注册] 已开放，间隔 %d 秒，每个地址每日上限 %d", s.registration.policy.Interval, s.registration.policy.Limit)
	} else {
		cfg.events.print("[注册] 未开放")
	}
	v := cfg.setup.Numbers
	s.policy = session.Policy{Interval: uint32(v["fctime"]), Count: uint32(v["fccount"]), Wait: uint32(v["fcwait"]), KickFast: v["unfairuserdown"] == 1, KickMacro: v["macrouserdown"] == 1}
	s.route.onlineElsewhere = s.table.OnlineElsewhere
	s.route.handlers = reports(&s.policy, cfg.messages[1382], nil)
	s.noCompress = v["nocompress"]
	defer s.closePeers()
	if file, e := os.Open("dict_s2c.txt"); e == nil {
		s.dict, _ = io.ReadAll(io.LimitReader(file, protocol.DictionaryLimit))
		file.Close()
	}
	steps := map[game.Phase]game.Step{game.Accept: s.accept, game.Connections: s.step}
	var instanceLost <-chan error
	if cfg.store != nil {
		begin = time.Now()
		if err := s.initWorld(); err != nil {
			return fmt.Errorf("世界初始化失败：%w", err)
		}
		cfg.events.print("[世界] 初始化完成，耗时 %s", elapsed(begin))
		epoch := time.Now()
		seed := random.Seed(epoch.UnixNano(), time.Since(epoch).Nanoseconds(), os.Getpid())
		rng := random.New(seed)
		s.luckRoll = rng.Selection.Next
		s.boxes.roll = rng.Selection.Between
		s.gmStore = cfg.store
		s.registerGameplay()
		s.route.handlers["shortcut"] = s.shortcutHandler(cfg.shortcut.SetShortcut, cfg.shortcut.ReadShortcuts)
		s.route.handlers["select"] = s.selectCharacter(cfg.store, s.enter)
		s.route.handlers["logout"] = reports(&s.policy, cfg.messages[1382], s.logout)["logout"]
		s.itemRoll = func(a, b int) int { return int(rng.Battle.Between(int32(a), int32(b))) }
		s.petFactory = character.PetFactory{
			Data: cfg.data, Config: cfg.primary, Identity: character.NewGenerator(seed), Roll: s.itemRoll,
			Shuffle:      func(a, b int) int { return int(rng.Pet.Between(int32(a), int32(b))) },
			WalkInterval: cfg.setup.Numbers["walkinterval"],
		}
		s.route.handlers["list"] = s.listCharacters(cfg.store)
		s.route.handlers["delete"] = s.deleteCharacter(cfg.store.DeleteCharacter)
		s.route.handlers["creation"] = s.createCharacter(cfg.store)
		s.route.handlers["authenticate"] = s.authentication(cfg.store.Login)
		instance, recovered, err := cfg.store.StartInstance(ctx, cfg.setup.Text["gameservname"])
		if err != nil {
			return fmt.Errorf("取得单实例锁或恢复在线锁失败：%w", err)
		}
		defer instance.Close()
		instanceLost = instance.Lost()
		s.guilds, err = cfg.store.LoadGuilds(ctx)
		if err != nil {
			return fmt.Errorf("装载家族注册表失败：%w", err)
		}
		s.guildDB = cfg.store
		for _, g := range s.guilds {
			s.syncGuildGuardians(g)
		}
		reviews, err := cfg.store.LoadReviews(ctx, v["servernumber"])
		if err != nil {
			return fmt.Errorf("装载家族解散流水失败：%w", err)
		}
		s.loadGuildReviews(reviews)
		cfg.events.print("[在线锁] 已取得数据库独占运行权，回收残留账号及 IP 锁记录共 %d 行", recovered)
		workerCtx, stopWorkers := context.WithCancel(instance.Context(context.WithoutCancel(ctx)))
		q, err := newOrdered(workerCtx, 4, int(v["dbquenum"]))
		if err != nil {
			stopWorkers()
			return err
		}
		q.events = cfg.events
		defer func() {
			stopWorkers()
			q.pool.Stop()
			<-q.pool.Done()
			for q.collect() > 0 {
			}
		}()
		s.saves = &persistence{leaving: s.removePlayer, returned: s.returnToSelection, db: cfg.store, table: s.table, queue: q, players: make(map[session.ID]*player)}
		s.saves.houseNotice = s.fieldPetNotice
		s.saves.instanceLost = instanceLost
		factory := game.NPCFactory{Config: cfg.primary, Roll: s.itemRoll, Messages: cfg.messages}
		cfg.events.print("[世界] 固定 NPC 已生成 %d", s.world.SpawnNPCs(time.Now(), false, factory))
		s.dungeonWorkers.NewRandom = rng.NewDungeon
		defer s.cancelDungeons()
		s.bindWorldSteps(steps, workerCtx, factory)
	}
	loop, e := game.NewLoop(time.Unix(0, 0), 0, steps)
	if e != nil {
		return e
	}
	if _, err = fmt.Fprintf(out, "%s [就绪] cg-server %s/%s (%s)，启动耗时 %s，等待客户端连接 %s\n", time.Now().Format(time.DateTime), runtime.GOOS, runtime.GOARCH, runtime.Version(), elapsed(cfg.started), l.Address()); err != nil {
		return err
	}
	timer := time.NewTimer(0)
	defer timer.Stop()
	for {
		select {
		case <-ctx.Done():
			cfg.events.print("[关闭] 收到停止请求，正在处理存档及待完成任务")
			return s.shutdown(loop)
		case err := <-instanceLost:
			return fmt.Errorf("单实例锁连接失效，已停止服务，未存档进度可能丢失：%w", err)
		case err := <-l.Failed():
			return errors.Join(fmt.Errorf("网络监听中断：%w", err), s.shutdown(loop))
		case <-timer.C:
			loop.SetOffset(s.gameOffset)
			if e := loop.StepContext(ctx, time.Now()); e != nil {
				if e == ctx.Err() {
					return s.shutdown(loop)
				}
				return errors.Join(e, s.shutdown(loop))
			}
			timer.Reset(cfg.runtime.Idle)
		}
	}
}

func (s *server) bindWorldSteps(steps map[game.Phase]game.Step, workerCtx context.Context, factory game.NPCFactory) {
	steps[game.SpawnNPC] = func(t game.Tick) error {
		if s.world.SpawnNPCs(t.Game, true, factory) < 0 {
			return fmt.Errorf("NPC 生成时角色与地图对象不一致")
		}
		return nil
	}
	steps[game.Walk] = s.tickWalk
	steps[game.Battles] = s.tickBattles
	steps[game.PetMail] = s.tickPetMail
	steps[game.Houses] = s.tickHouses
	steps[game.NPCEvents] = s.tickNPCs
	steps[game.Ships] = s.tickShips
	steps[game.Boxes] = s.tickBoxes
	steps[game.WatchResults] = s.checkWatches
	steps[game.Dungeons] = func(t game.Tick) error { return s.tickDungeons(workerCtx, t) }
	steps[game.GuildReviews] = func(game.Tick) error {
		s.pollGuildReview()
		return nil
	}
	steps[game.Results] = s.saves.results
}

func (s *server) closePeers() {
	for _, p := range s.links {
		p.peer.Close()
	}
	for slot, p := range s.links {
		p.peer.Wait()
		delete(s.links, slot)
	}
	s.slots = nil
}

func (s *server) shutdown(loop *game.Loop) error {
	if s.stopped {
		return nil
	}
	s.draining = true
	loop.Drain()
	if s.socket != nil {
		s.socket.Close()
	}
	s.cancelDungeons()
	for _, p := range s.links {
		p.entry.Closing = true
		s.table.Disconnect(p.entry.ID, false)
	}
	if s.saves != nil {
		if err := s.saves.drain(context.Background()); err != nil {
			return fmt.Errorf("停止时存档未完成：%w", err)
		}
	}
	s.closePeers()
	if s.cfg.data != nil {
		if err := s.cfg.data.FlushRuntime(s.cfg.sources()); err != nil {
			return fmt.Errorf("运行数据写入失败：%w", err)
		}
	}
	s.stopped = true
	return nil
}

func (s *server) accept(t game.Tick) error {
	s.watchTime = int32(t.GameTime().Unix())
	select {
	case err := <-s.socket.DialFailed():
		s.cfg.events.print("[警告] 上游连接失败，将自动重试，连续失败不重复提示：%v", err)
	default:
	}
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
		s.cfg.events.print("[网络] 连接未获分配会话，来源 %s", host)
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
	if !up {
		s.cfg.events.print("[连接] 会话 %d，来源 %s", e.ID.Serial, host)
	}
	if up {
		s.cfg.events.print("[上游] TCP 已连接 %s，等待认证", conn.RemoteAddr())
		s.upstream = &upstream{events: s.cfg.events, id: e.ID, locked: s.table.Locked, deliver: s.receiveMailMessage}
		c := s.cfg.setup
		if !p.peer.Queue(s.upstream.login(c.Text["gameservname"], c.Text["acpasswd"], c.Numbers["servernumber"])) {
			p.peer.Close()
		}
	}
}
func (s *server) step(t game.Tick) error {
	if t.Draining || s.draining {
		for _, slot := range s.slots {
			if p := s.links[slot]; p != nil && !s.flushBatch(p) {
				p.entry.Closing = true
			}
		}
		return nil
	}
	s.roundOffset = t.GameTime().Sub(t.Wall)
	s.refreshEffects(t.GameTime())
	for _, slot := range s.slots {
		p := s.links[slot]
		if s.advance(p, t.Wall) {
			continue
		}
		p.peer.Close()
		dropped := p.entry.Phase() == session.Online
		s.table.Disconnect(p.entry.ID, dropped)
		if dropped && s.saves != nil {
			if v := s.saves.players[p.entry.ID]; v != nil {
				s.releaseStall(v)
				s.cancelTrade(p.entry.ID, v)
			}
			s.cfg.events.print("[掉线] 会话 %d，角色编号 %d，正在存档", p.entry.ID.Serial, p.owner.Registration)
			if !s.saves.save(p.entry.ID) {
				if _, queued := s.saves.pending[p.entry.ID]; !queued {
					s.cfg.events.print("[警告] 会话 %d，无法生成离线存档，保留账号锁", p.entry.ID.Serial)
				}
			}
		}
		delete(s.links, slot)
		if p.entry.Upstream {
			s.cfg.events.print("[上游] 连接已断开，将自动重连")
			s.upstream = nil
			s.socket.Disconnected()
		} else {
			s.cfg.events.print("[断开] 会话 %d，来源 %s", p.entry.ID.Serial, p.ip)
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
		return s.flushBatch(p) && p.peer.Pending() > 0
	}
	if !p.eof && e.Phase() == session.Online && len(s.mailbox[p.owner]) != 0 {
		s.flushMail(p)
		if e.Closing {
			return false
		}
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
				return s.flushBatch(p) && p.peer.Pending() > 0
			}
			break
		}
		var status outcome
		var reply []byte
		if e.Upstream {
			ready := s.upstream.ready
			status, reply = s.upstream.receive(e.ID, line)
			if !ready && s.upstream.ready {
				s.recheckGuildReviews()
			}
		} else if p.stream.Registration() {
			status, reply = s.register(p, line)
		} else {
			status, reply = s.route.routeAt(e, p.owner, line, now, now.Add(s.roundOffset))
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
	return !e.Closing && s.flushBatch(p)
}

func (s *server) flushBatch(p *link) bool {
	return p.batch.Flush(func(raw []byte) bool {
		b, err := p.stream.Encode(raw, s.dict, false)
		return err == nil && p.peer.Queue(b)
	})
}

func (s *server) sendRemoval(p *link, number int) {
	if !p.batch.Remove(int32(number)) || !s.flushBatch(p) {
		p.entry.Closing = true
	}
}

func (s *server) initWorld() error {
	s.ships = make(map[int32]*game.Ship)
	if s.cfg.data != nil {
		for id, ship := range s.cfg.data.Travel.Ships {
			if route := game.NewShip(ship); route.Scheduled() {
				s.ships[id] = route
			}
		}
	}
	n := s.cfg.setup.Numbers
	var err error
	s.world, err = game.NewWorld(s.cfg.data, game.Capacity{Connections: int(n["fdnum"]), Dummies: int(n["dummynum"]), Pets: int(n["petnum"]), NPCs: int(n["othercharnum"]), Objects: int(n["objnum"]), Items: int(n["itemnum"]), Battles: int(n["battlenum"]), Dungeons: int(n["autodungeonnum"]), MapJobs: int(n["mapjobnum"])})
	if err == nil && n["autodungeonnum"] > 0 && n["mapjobnum"] > 0 {
		s.dungeonSlots = resource.NewDungeonSlots(int(n["autodungeonnum"]))
		s.dungeonWorkers = resource.DungeonWorkers{Slots: s.dungeonSlots, Queue: resource.NewDungeonQueue(int(n["mapjobnum"])), Spawn: func(keys []resource.DungeonKey, now int32) bool {
			return s.world.SpawnDungeonNPCs(keys, now, s.npcChange)
		}}
	}
	return err
}
