# Bridge script (needs TAG): log server vs client position and gap for every crate (FPOS).
import cargo_driver as d
s=d.crates(d.pc('server')); c=d.crates(d.pc('client'))
out('FPOS '+TAG+' '+' | '.join('%s srv(%.0f,%.0f,%.0f) cli(%.0f,%.0f,%.0f) gap %.1f' % (k, s[k].get_actor_location().x, s[k].get_actor_location().y, s[k].get_actor_location().z, c[k].get_actor_location().x, c[k].get_actor_location().y, c[k].get_actor_location().z, (s[k].get_actor_location()-c[k].get_actor_location()).length()) for k in sorted(s)))
