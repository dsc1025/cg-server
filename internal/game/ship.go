package game

import "github.com/dsc1025/cg-server/internal/resource"

type Ship struct {
	ID, Harbor  int32
	route       [][3]int32
	stop, state int
	deadline    int64
}

func NewShip(ship resource.Ship) *Ship {
	return &Ship{ID: ship.Fields[0], Harbor: ship.Fields[18], route: ship.Route(), state: 1}
}

func (s *Ship) Docked() bool { return s != nil && s.state == 1 }

func (s *Ship) Scheduled() bool {
	return s != nil && s.state >= 1 && s.state <= 3 && len(s.route) <= 5 && s.stop >= 0 && s.stop < len(s.route)
}

func (s *Ship) Arrival(now int64, harbor int32) (int64, bool) {
	if !s.Scheduled() {
		return 0, false
	}
	for _, stop := range s.route {
		if stop[0] == harbor {
			if s.Docked() && s.Harbor == harbor {
				return 0, true
			}
			remaining := int64(int32(s.deadline)) - int64(int32(now))
			return max(0, s.travelSeconds(remaining, harbor)), true
		}
	}
	return 0, false
}

func (s *Ship) Advance(now int64) {
	if len(s.route) == 0 || now < s.deadline {
		return
	}
	stop := s.route[s.stop]
	switch s.state {
	case 1:
		s.state, s.deadline = 2, now+int64(stop[2])
	case 2:
		s.state, s.deadline = 3, now+15
	case 3:
		s.stop = (s.stop + 1) % len(s.route)
		s.Harbor, s.state, s.deadline = stop[0], 1, now+int64(s.route[s.stop][1])
	}
}

func (s *Ship) Seconds(now int64, target int32, specified bool) int32 {
	if s == nil || len(s.route) == 0 {
		return -1
	}
	i := s.stop
	if !specified {
		target = s.route[i][0]
	}
	seconds := s.deadline - now
	if s.Docked() && s.Harbor == target {
		if specified {
			return int32(seconds)
		}
		return 0
	}
	return int32(s.travelSeconds(seconds, target))
}

func (s *Ship) travelSeconds(seconds int64, target int32) int64 {
	i := s.stop
	if s.state == 1 {
		seconds += int64(s.route[i][2]) + 15
	} else if s.state == 2 {
		seconds += 15
	}
	for count := 0; s.route[i][0] != target && count < 100; count++ {
		i = (i + 1) % len(s.route)
		seconds += int64(s.route[i][1]) + int64(s.route[i][2]) + 15
	}
	return seconds
}
