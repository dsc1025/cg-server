package app

type jobKind uint8

const (
	jobAUTH jobKind = iota + 1
	jobLIST
	jobUNLOCK
	jobSELECT
	jobSAVE
	jobDELETE
	jobCREATE
	jobCHECKPOINT
	jobGUILD_DISSOLVE
	jobUNLOCK_SELECTION
	jobSET_TRIAL
	jobRESET_VERUP_KEY
	jobCDKEY_SEARCH
	jobISAO_SEARCH
	jobCHANGE_ISAO_ID
	jobVERUP
	jobGET_GUILD
	jobCREATE_GUILD
	jobMOVE_CHARACTER
	jobGUILD_REVIEW
	jobREGISTER_INFO
	jobREGISTER
)

type contract struct{ name, input, order, output, callback, release string }

var contracts = [...]contract{
	jobAUTH:             {"AUTH", "account,password,ip", "account", "trial,message", "login", "drop values"},
	jobLIST:             {"LIST", "account,ip", "account", "characters,trial", "login", "drop values"},
	jobUNLOCK:           {"UNLOCK", "account", "account", "released", "upstream", "drop values"},
	jobSELECT:           {"SELECT", "account,registration,ip", "account", "bundle,lock", "selection", "release stale lock and bundle"},
	jobSAVE:             {"SAVE", "lock,bundle", "account", "saved,unlocked", "logout", "retain snapshot until settled"},
	jobDELETE:           {"DELETE", "account,registration", "account", "deleted,message", "selection", "drop values"},
	jobCREATE:           {"CREATE", "account,bundle", "account", "created,message", "selection", "drop bundle"},
	jobCHECKPOINT:       {"CHECKPOINT", "lock,bundle", "account", "saved", "online", "retain snapshot until settled"},
	jobGUILD_DISSOLVE:   {"GUILD_DISSOLVE", "guildID", "guild", "review,failedQueries", "guild", "drop values"},
	jobUNLOCK_SELECTION: {"UNLOCK_SELECTION", "lock", "account", "releasedIfOwned", "selection", "retain lock until settled"},
	jobSET_TRIAL:        {"SET_TRIAL", "account,trial", "version", "updated", "upstream", "drop values"},
	jobRESET_VERUP_KEY:  {"RESET_VERUP_KEY", "productKey", "version", "updated", "upstream", "drop values"},
	jobCDKEY_SEARCH:     {"CDKEY_SEARCH", "searchAccount", "lookup", "lookupText", "upstream", "drop lookup text"},
	jobISAO_SEARCH:      {"ISAO_SEARCH", "searchAccount", "lookup", "lookupText", "upstream", "drop lookup text"},
	jobCHANGE_ISAO_ID:   {"CHANGE_ISAO_ID", "target,searchAccount", "identity", "updated", "upstream", "drop values"},
	jobVERUP:            {"VERUP", "account,mode,time,productKey", "version", "updated,message", "upstream", "drop values"},
	jobGET_GUILD:        {"GET_GUILD", "guildID,server", "guild", "leader,members,message", "upstream", "drop values"},
	jobCREATE_GUILD:     {"CREATE_GUILD", "leader,guild,limit,server", "account+server", "guildID,guild", "guild", "transfer or drop guild"},
	jobMOVE_CHARACTER:   {"MOVE_CHARACTER", "source,target,registration,reverse", "bothAccounts", "forwardMoved,registration", "upstream", "drop values"},
	jobGUILD_REVIEW:     {"GUILD_REVIEW", "review", "guild", "status", "guild", "drop values"},
	jobREGISTER_INFO:    {"REGISTER_INFO", "ip", "ip", "message", "registration", "drop values"},
	jobREGISTER:         {"REGISTER", "account,password,ip,clientInfo", "ip+account", "message", "registration", "drop values"},
}

func (k jobKind) valid() bool { return k >= jobAUTH && k <= jobREGISTER }
