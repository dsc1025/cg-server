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
	loginGate        loginGateContext
	stalls           map[game.Cell]*player
	nextStall        int32
	petMail          []petDelivery
	petMailCursor    int32
	mailbox          map[character.Key][]pendingMail
	mailCount        int
	ships            map[int32]*game.Ship
	gmStore          gmAccountStore
	petFactory       character.PetFactory
	lastEffectSecond int64
	guildTimeActive  bool
	world            *game.World
	draining         bool
	luckRoll         func() uint32
	itemRoll         func(int, int) int
	itemEncounter    func(*player, int)
	boxes            boxRuntime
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
		s.route.handlers["warp_event"] = s.receiveWarp
		s.route.handlers["growth"] = s.receiveGrowth
		s.route.handlers["own_title"] = s.receiveTitle
		s.route.handlers["title"] = s.receiveTitle
		s.route.handlers["position"] = s.receivePosition
		s.route.handlers["skill_order"] = s.receiveSkillOrder
		s.route.handlers["pet_skill_order"] = s.receiveSkillOrder
		s.route.handlers["inventory"] = s.receiveInventory
		s.route.handlers["pet_name"] = s.receivePetName
		s.route.handlers["pet_swap"] = s.receivePetSwap
		s.route.handlers["pet_states"] = s.receivePetStates
		s.route.handlers["pet_equipment"] = s.receivePetEquipment
		s.route.handlers["bank_page"] = s.receiveBankPage
		s.route.handlers["bank_window"] = s.receiveBankWindow
		s.route.handlers["npc_window"] = s.receiveNPCWindow
		s.route.handlers["party"] = s.receiveParty
		s.route.handlers["party_window"] = s.receiveParty
		s.route.handlers["addressbook_exchange"] = s.receiveAddressBook
		s.route.handlers["addressbook_remove"] = s.receiveAddressBook
		s.route.handlers["item_targets"] = s.receiveItemTargets
		s.route.handlers["character_parameter"] = s.receiveParameter
		s.route.handlers["skill"] = s.receiveSkill
		s.route.handlers["recipe_list"] = s.receiveRecipes
		s.route.handlers["item_stamp"] = s.receiveItemStamp
		s.route.handlers["item_activation"] = s.receiveItem
		s.route.handlers["item_use"] = s.receiveItem
		s.route.handlers["trade_targets"] = s.receiveTrade
		for _, key := range []string{"stall_start", "stall_browse", "stall_end", "stall_purchase"} {
			s.route.handlers[key] = s.receiveStall
		}
		s.gmStore = cfg.store
		s.route.handlers["chat"] = s.receiveChat
		s.route.handlers["battle_command"] = s.receiveBattleCommand
		s.route.handlers["login_gate"] = s.receiveLoginGate
		s.route.handlers["watch_start"] = s.receiveBattleMenu
		s.route.handlers["watch_window"] = s.receiveBattleMenu
		s.route.handlers["mail"] = s.receiveMail
		s.route.handlers["pet_mail"] = s.receivePetMail
		s.route.handlers["profile_mail"] = s.receiveProfileMail
		s.route.handlers["profile_window"] = s.receiveProfileWindow
		s.route.handlers["shovel_window"] = s.receiveShovelWindow
		s.route.handlers["profile_query"] = s.receiveProfileQuery
		for _, name := range []string{"profile_contact_remove", "profile_visibility", "profile_update", "profile_categories", "profile_detail"} {
			s.route.handlers[name] = s.receiveProfile
		}
		for _, name := range []string{"item_drop", "pet_drop", "gold_drop", "pickup"} {
			s.route.handlers[name] = s.receiveGround
		}
		s.route.handlers["walk"] = s.receiveWalk
		s.route.handlers["client_flags"] = s.clientFlags
		s.route.handlers["map"] = s.mapRequest
		s.route.handlers["select"] = s.selectCharacter(cfg.store, s.enter)
		s.route.handlers["logout"] = reports(s.policy, cfg.messages[1382], s.logout)["logout"]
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
		factory := game.NPCFactory{Config: cfg.primary, Roll: s.itemRoll, Messages: cfg.messages}
		cfg.events.print("[世界] 固定 NPC 已生成 %d", s.world.SpawnNPCs(time.Now(), false, factory))
		steps[game.SpawnNPC] = func(t game.Tick) error {
			s.world.SpawnNPCs(t.Game, true, factory)
			return nil
		}
		steps[game.Walk] = s.tickWalk
		steps[game.Battles] = s.tickBattles
		steps[game.PetMail] = s.tickPetMail
		steps[game.NPCEvents] = s.tickNPCs
		steps[game.Ships] = s.tickShips
		steps[game.Boxes] = s.tickBoxes
		steps[game.Results] = s.saves.results
	}
	loop, e := game.NewLoop(time.Now(), 0, steps)
	if e != nil {
		return e
	}
	if _, err = fmt.Fprintf(out, "%s [就绪] cg-server %s/%s (%s)，启动耗时 %s，等待客户端连接 %s\n", time.Now().Format(time.DateTime), runtime.GOOS, runtime.GOARCH, runtime.Version(), elapsed(cfg.started), l.Address()); err != nil {
		return err
	}
	delay := max(time.Millisecond, cfg.runtime.Idle)
	ticker := time.NewTicker(delay)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			cfg.events.print("[关闭] 收到停止请求，正在处理存档及待完成任务")
			s.draining = true
			loop.Drain()
			if s.saves != nil {
				deadline, cancel := context.WithTimeout(context.Background(), 10*time.Second)
				defer cancel()
				if err := s.saves.drain(deadline); err != nil {
					return fmt.Errorf("停止时存档未完成：%w", err)
				}
			}
			if cfg.data != nil {
				if err := cfg.data.FlushRuntime(cfg.sources()); err != nil {
					return fmt.Errorf("运行数据写入失败：%w", err)
				}
			}
			return nil
		case err := <-instanceLost:
			return fmt.Errorf("单实例锁连接失效，已停止服务，未存档进度可能丢失：%w", err)
		case err := <-l.Failed():
			return fmt.Errorf("网络监听中断：%w", err)
		case now := <-ticker.C:
			if e := loop.Step(now); e != nil {
				return e
			}
		}
	}
}
func (s *server) accept(t game.Tick) error {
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
	s.refreshEffects(t.Wall)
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
		return p.peer.Pending() > 0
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
	s.ships = make(map[int32]*game.Ship)
	if s.cfg.data != nil {
		for id, ship := range s.cfg.data.Travel.Ships {
			s.ships[id] = game.NewShip(ship)
		}
	}
	n := s.cfg.setup.Numbers
	var err error
	s.world, err = game.NewWorld(s.cfg.data, game.Capacity{Connections: int(n["fdnum"]), Dummies: int(n["dummynum"]), Pets: int(n["petnum"]), NPCs: int(n["othercharnum"]), Objects: int(n["objnum"]), Items: int(n["itemnum"]), Battles: int(n["battlenum"]), Dungeons: int(n["autodungeonnum"]), MapJobs: int(n["mapjobnum"])})
	return err
}
