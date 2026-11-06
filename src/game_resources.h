#ifndef CG_GAME_RESOURCES_H
#define CG_GAME_RESOURCES_H

#include "game_pools.h"
#include "login_network.h"
#include "login_worker.h"
#include "game_service.h"
#include "battle_exit.h"
#include "battle_network.h"

typedef struct cg_game_generation_resources cg_game_generation_resources;
typedef struct cg_game_session_resources cg_game_session_resources;
typedef struct cg_game_walk_resources cg_game_walk_resources;
typedef struct cg_game_riding_resources cg_game_riding_resources;
typedef struct cg_game_battle_resources cg_game_battle_resources;

typedef struct {
    cg_login_entry_state_context state;
    cg_login_entry_context entry;
    cg_character_logout_context logout;
    int (*cleanup)(void *context, const cg_character_runtime *character, uint32_t current_time);
    void *cleanup_context;
} cg_game_session_context;

typedef struct {
    size_t capacity;
    uint32_t floor_seeds[2];
    uint32_t shuffle_seeds[2];
    /* Empty selects each dungeon configuration's own name. */
    const unsigned char *base_name;
    int debug;
    cg_dungeon_generation_hooks hooks[2];
    void *users[2];
    cg_dungeon_lifecycle_hooks lifecycle;
    void *lifecycle_context;
} cg_game_generation_context;

typedef struct {
    const char *setup_path;
    const char *primary_path;
    cg_game_data_paths paths;
    cg_game_data_limits limits;
    /* Zero uses setup fdnum. */
    size_t connection_count;
    size_t buffer_capacity;
    size_t queue_capacity;
    cg_item_template_random random;
    void *random_context;
    cg_encounter_dungeon_lookup dungeon_lookup;
    void *dungeon_context;
    /* Full-width draws for native luck rejection sampling. */
    uint32_t (*selection_random)(void *context);
    void *selection_random_context;
    uint8_t debug_level;
} cg_game_resources_context;

typedef struct {
    cg_setup_config *setup;
    cg_primary_config *primary;
    cg_game_data *data;
    cg_game_pools *pools;
    cg_login_queue queue;
    cg_login_network network;
    cg_login_chat_context chat;
    int queue_initialized;
    int network_initialized;
    cg_login_worker *workers;
    size_t worker_count;
    char *server_name;
    cg_character_data_lookup character_lookup;
    uint32_t (*selection_random)(void *context);
    void *selection_random_context;
    cg_game_generation_resources *generation;
    cg_game_session_resources *sessions;
    cg_game_walk_resources *walk;
    cg_game_riding_resources *riding;
    cg_character_skill_execution_context *skills;
    cg_game_battle_resources *battle;
} cg_game_resources;

/* Paths/limits provide caller defaults; file overrides are applied before loading.
   Random callback state remains borrowed. No listeners, threads or databases are started. */
int cg_game_resources_create(const cg_game_resources_context *context, cg_game_resources **out);
/* Configurations and messages transfer on success only. Paths/limits and random state stay borrowed. */
int cg_game_resources_create_loaded(const cg_game_resources_context *context,
                                       cg_primary_config *primary, cg_setup_config *setup,
                                       cg_localized_messages *messages, cg_game_resources **out);
/* Opens separate connections to an existing database; NULL server_name uses setup gameservname.
   No schema or thread changes.
   Call before starting service workers. Failure leaves the resource container unchanged. */
int cg_game_resources_open_workers(cg_game_resources *resources, const char *database_path,
                                     size_t count, const char *server_name,
                                     int ip_limit, int busy_milliseconds);
/* Uses setup dbservname/dbport/dbusername/dbpassword/dbdatabasename/dbcharset.
   Opens connections only; does not create or migrate tables. */
int cg_game_resources_open_mysql_workers(cg_game_resources *resources, size_t count,
                                           const char *server_name, int ip_limit);
/* Bind before entry/logout/generation setup. Action contexts remain caller-owned. */
int cg_game_resources_bind_service(cg_game_resources *resources, cg_game_service_context *context,
                                      cg_login_selection_context *selection,
                                      cg_login_inventory_action_context *actions);
/* Owns two workspaces/random states; hook state remains borrowed. Bind before service start.
   hooks[].specials must be NULL; private specials are assigned here. */
int cg_game_resources_bind_generation(cg_game_resources *resources, cg_game_service_context *service,
                                         const cg_game_generation_context *context);
/* Owns state/entry/logout bindings and copies the entry tail. Nested callback state remains borrowed.
   Requires an unbound network; failure restores actions->state and leaves the network unbound. */
int cg_game_resources_bind_sessions(cg_game_resources *resources, const cg_game_service_context *service,
                                       cg_login_inventory_action_context *actions,
                                       const cg_game_session_context *context);
/* Copies queue/step/effect/area contexts; other referenced contexts and callback state remain borrowed.
   Bind before service start. */
int cg_game_resources_bind_walk(cg_game_resources *resources, const cg_game_service_context *service,
                                   const cg_login_walk_action_context *configuration);
/* Copies riding/mount/dismount contexts after entry-state binding; callbacks/text remain borrowed. */
int cg_game_resources_bind_riding(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_login_riding_context *configuration);
/* Copies the execution context and binds loaded tables; nested execution contexts remain borrowed. */
int cg_game_resources_bind_skills(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_character_skill_execution_context *configuration);
/* Before battle binding/start; fills enemy tables, allocation settings and native character defaults.
   Zero count uses othercharnum; nonzero must match the shared partition capacity.
   Shuffle and identity generation are supplied by the caller.
   NULL type_mask uses the native empty extended-type registry, excluding Lua registration. */
int cg_game_resources_create_enemies(cg_game_resources *resources, size_t count,
                                        const cg_battle_enemy_generation_context *configuration,
                                        uint32_t (*type_mask)(void *context, int type), void *context);
/* Copies runtime/create/start, encounter/party/success/failure, finish/exit and execution/turn/finalize contexts.
   Copies finish/failure death contexts and rebases owned reward/exit references; missing fame uses pool rules.
   Other action-layer death contexts and supplied injury/fame/skill state remain borrowed.
   Copies encounter entry/enemy-placement contexts and rebases their shared entry; mutable presentations remain borrowed.
   Copies provided initialization/position contexts; their order/output and other state remain borrowed.
   Missing initialization random callbacks with empty callback state use the pool random source.
   Copies provided command cycles and scene/player/finish contexts; nested skills/output remain borrowed.
   Copies provided execution-step/dispatch contexts; remaining action subcontexts, queues and buffers stay borrowed.
   Copies action open/begin/finish/close contexts, preserving shared action/fever state and flush callback linkage.
   Copies a provided common support context and its direct dispatch children, rebasing matching shared references.
   Empty common support battle/skill/target/output references use the turn action; empty child commands use that common context.
   Copies nested random-effect status/death/revive/sacrifice configurations and preserves matching shared command references.
   Missing nested random-sacrifice score notifications use the network, including delayed upstream startup.
   Copies supplied direct/random status application settings, preserving shared application and skill references.
   Missing status application settings use the command skills and confirmed statusresistancemode configuration.
   Empty status message bindings without custom seal callbacks use the existing network adapter.
   Copies or constructs status/cure/random-status barrier settings against their command battle/access/skill references.
   Empty common-support FP/blocked notifications use the existing enemy-FP and network adapters.
   Missing common-support fame uses pool rules; independent command contexts and deeper callback state stay borrowed.
   Empty owned substitute/erosion/cure/reverse/forced-death notification bindings use the existing network adapters.
   Empty owned revive notifications use the action output and its driver-bound deferred buffer; target scratch stays borrowed.
   Nested random-effect revive notifications use a separate binding unless they share the direct revive configuration.
   Copies direct heal execution/access; missing fame/random use pool rules and empty percent notifications use the network.
   Empty heal battle/skill/target/output references use the turn action; missing treatment rows use loaded data and blocked text uses message 740.
   Missing heal access requires pool-owned actors and uses existing enemy status read/write adapters.
   Copies magic execution/calculation/start and supplied attack-formula configurations; missing start fame uses pool rules.
   Missing magic calculation/start settings are constructed from the validated turn action battle/skills/targets/output.
   Copies magic death resolution/settlement/death/exit and death notifications, rebasing matching death references.
   Missing magic death/settlement/actor configuration defaults to the owned finish death; missing enemies use finish actors.
   Owned forced-death/sacrifice/random-death contexts sharing the supplied magic death or notifications are rebased to its owned copies.
   Magic death loot reuses matching owned finish loot or copies independent settings; missing settings/random use the battle/pool configuration.
   Magic death loot must share the finish item pool, capacity and pooled mode.
   Missing magic death fame uses pool rules; empty duel/death/exit notifications use existing network adapters.
   Empty normal-death notifications use a private per-battle snapshot and the current network configuration.
   Copies supplied magic fly/party/message configurations; missing fly points/random use loaded points and pool random.
   Empty supplied death-message callbacks use the network, preserving their enable flag and text formats.
   Missing magic death messages use the network message switch; missing player/other fly formats use messages 695/696.
   Empty supplied fly movement callbacks use the existing network warp chain, including linked followers and map refresh.
   Missing magic exit/fly configurations use the owned battle exit and loaded defaults; missing fly party hooks use a private network binding.
   Custom fly movement callbacks, party callback state and message strings remain caller supplied.
   Copies supplied magic injury configuration or constructs it from the same battle/character/output references.
   Missing injury random uses the pool source; empty enemy access uses the canonical enemy-store adapter.
   Missing injury message format uses localized message 664.
   Injury text, mutable magic damage state, targets, equipment and deeper death contexts and result buffers remain borrowed.
   Copies magic equipment entry/wear settings, validates their output/skill linkage and defaults an empty wear random source.
   Missing equipment/aftermath/break/removal/type settings are constructed from the current action and shared pools.
   Missing wear settings use confirmed native startup rates; copied floor settings default to existing built-in exemptions.
   Copies magic equipment aftermath/break/removal settings and defaults empty removal notifications to existing network adapters.
   Copies magic equipment type and break-snapshot settings; missing classification uses native built-ins and the empty extension registry.
   Missing break snapshots use the current roster/access/output and bound head-gear display settings.
   Copies or constructs half/low durability hints, rebases matching type references and defaults text to messages 659-663/741.
   Copies or constructs magic wear hints with the action output, localized item format 661, separator 659 and suffix 742.
   Copies or constructs protection/consumption settings, defaulting empty inventory updates through the network.
   The turn driver refreshes protection time in its action-local copy; supplied callback state stays borrowed.
   Owned magic/heal/common-support skill experience defaults to the turn execution record and must share its skill context.
   Explicit experience records for those roots must match the turn execution record to retain clock/update linkage.
   Missing magic calculation/death AI and death talk use the turn-finalization contexts after battle/access/output checks.
   AI clocks and talk state remain borrowed from those contexts.
   Copies magic tribe settings, defaulting absent base/job tables to loaded data and retaining built-in tribe relations.
   Missing mutable magic damage state is privately constructed from magic critical/element settings, maxtechlevel and loaded treatments.
   Supplied mutable damage state retains its settings; matching attack-formula calculation references are rebased together.
   Missing magic attack formula/rates/relation/RSS use the owned calculation, confirmed magic scaling settings and loaded resistance table.
   Missing ordinary/attack magic result buffers use separate per-battle storage; supplied result buffers remain borrowed.
   Missing magic position_values uses the step hit-count array; explicit arrays must match and remain distinct from turn totals.
   Copies magic hit gates; empty gates use existing barrier/guard/dummy implementations and private dedicated dummy item notifications.
   Default dummy consumption reads the current network time at invocation.
   Missing magic blocked text uses message 740; the turn driver resolves the current caster name when needed.
   Copies magic target settings; private random adapters preserve independent bounded/full-width callback state.
   Missing target draws use pool/selection random sources, and missing target tech/weapon access uses the magic skill/AI contexts.
   Copies provided level-average and next-wave/entry contexts; AI/generation state remains borrowed.
   Copies finish-actor, reward distribution/loot and provided grant/player/pet/tail/loot-reward contexts.
   Supplied growth/credit, rate tables and distinct nested loot configurations remain borrowed.
   Missing reward growth contexts use loaded experience, maxlevel, charuppoint, petuppoint and maxallocpoint.
   Missing reward credit contexts use the loaded party-experience table/switch and native built-in fallback rates.
   Missing reward-tail passive tables use loaded skills; skill experience may use the provided turn execution context.
   Copies loot-reward display settings, defaulting to built-in images without extension callbacks.
   Loot-reward audit callbacks remain required and caller supplied.
   Missing connection/resource notifications use the network and dAgg packet.
   Missing clear-effect handling broadcasts action 0 without the source player.
   Missing success callbacks refresh the weapon image and broadcast entry events 40/42/44.
   Missing party callbacks flush pending motion/removal records and recalculate the entered pet.
   Missing start callbacks use login calculation, world refresh and localized busy notice.
   Missing enemy-command handling uses the initialized pool and loaded AI tables.
   Missing finish speed checks use the network; bind commands before polling or service start.
   Source execution time fields, other arrays, nested state and callbacks remain borrowed;
   allocate pool storage and prepare those arrays before binding. */
int cg_game_resources_bind_battle(cg_game_resources *resources, const cg_game_service_context *service,
                                     const cg_battle_runtime_context *runtime,
                                     const cg_battle_encounter_create_context *creation);
/* Bind after battle resources and before service start. Copies one input record per battle;
   NULL inputs construct submit/attack configurations from the runtime, bound skills and selection inventory limit.
   Default cheat policy follows network anitcheatingflg; explicit inputs retain their supplied policy.
   NULL network configuration reads the message switch from setup battledebugmsg.
   copies joins and fills absent joins from command-cycle skill contexts when available.
   Copies submit/attack/skill execution contexts; native skill submission is rebound to the owned submit.
   Missing skill execution uses the bound skill configuration; custom callback state remains borrowed.
   Missing item categories use native built-in categories, with unregistered extensions returning -1.
   Missing type masks return zero for the native empty extended-type registry; built-in weapon checks remain separate.
   Missing work results and account-disable callbacks use the network.
   Missing encounter-item notifications use the network and the entry inventory configuration.
   Default inactive encounter-item text uses message 754, independent of battledebugmsg.
   Empty exit notification configurations use the network; partial/custom callback sets remain caller configured.
   Custom exit sets must provide the common equipment/skill/player/pet/recalculation notifications.
   Empty initialization/position notification configurations use the network.
   Default initial skill-experience lock text uses message 699.
   Missing command effects use the runtime; empty cycle/player/finish notifications use the network.
   Partial command notification sets must provide every callback required by the cycle and timeout path.
   Missing turn-result delivery uses the network after validating the turn/end action linkage.
   Missing level-average messages and empty next-wave item notifications use the network.
   Empty reward-grant level/skill/inventory notifications use the network.
   Missing finish-actor duel notifications with an empty context use the network, including delayed upstream startup.
   Owned default reward credit contexts bind the existing network debug notification.
   Empty reward player/pet/tail notifications use the network; default gain/level text uses messages 654/655.
   Partial reward notification sets must satisfy the existing grant/player/pet/tail requirements before publication.
   Missing reward fever checks use the network and configured fevermax.
   Missing party rates use partyexprate; nonpositive experience multipliers use baseexprate (minimum 1).
   Binding failure restores owned notification/effect configurations before allowing a retry.
   Missing attack replacement uses suit skills and maxtechlevel; target contexts are copied.
   Missing targets use the turn execution context or are built from the command-cycle weapons and pool random source.
   Copies withdrawal configuration; defaults use the battle exit, party hooks/network leave and message 680.
   Other nested contexts and notification configuration remain borrowed. */
int cg_game_resources_bind_battle_commands(cg_game_resources *resources,
                                             const cg_battle_network_context *configuration,
                                             const cg_battle_network_command_input *inputs);
/* Bind native return callbacks after commands; join contexts and message storage remain borrowed. */
int cg_game_resources_bind_battle_return(cg_game_resources *resources,
                                           const cg_battle_return_context *configuration);
/* Close the service and stop all other users before freeing; resources are not a save path. */
void cg_game_resources_free(cg_game_resources *resources);

#endif
