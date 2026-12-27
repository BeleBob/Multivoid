// coop/dev/bucket_pour_drill.h -- the bucket pour and fill drill: a client's tipped pour and a carried bucket's fill are
// the host's. Dev only; the rows are bucket_pour_drill and bucket_pour_red (config_registry_rows_dev_bucket_pour.inc).

#pragma once

namespace coop::net { class Session; }

namespace coop::dev::bucket_pour_drill {

// Per gameplay tick: one arm, by the row's value (a latched read when off).
void Tick(coop::net::Session* session);

// Session end: back to the first step, the shared bucket drill's stage and the fill bucket's tick watch's target.
void OnDisconnect();

}  // namespace coop::dev::bucket_pour_drill
