#define VENUS_TOUCH_HOST_TEST 1
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include "venus_touch.c"

/* The actual driver is compiled into this TU. This model checks access
 * boundaries, transfer lengths/packing, partial RX, deadlines and stop
 * behavior. It does not claim to model undocumented GENI electrical state. */
static uint32_t gcc_regs[VT_GCC_SIZE / 4u];
static uint32_t tlmm_regs[VT_TLMM_SIZE / 4u];
static uint32_t se_regs[VT_SE_SIZE / 4u];
static uint64_t now_ns, sleep_deadline, hid_ready_at;
static unsigned se_reads, se_writes, writes, aborts, scans, resets;
static unsigned thread_starts, terminated, hid_count, tests;
static unsigned opcode, expected, position, reply_size, reply_position;
static unsigned queued, queue_position;
static uint8_t last_command[256], reply[256], event_queue[256];
static uint8_t model_id[2];
static bool stall_tx, corrupt_rx_count, corrupt_rx_last, rcg_stall;
static bool scan_error, reset_pending;
static int boot_venus, boot_enabled, boot_stage;
struct simulated_hid_event { int slot, down, x, y; };
static struct simulated_hid_event hid_events[16];

static uint32_t *
reg_address(vm_offset_t base, uint32_t off)
{
	assert((off & 3u) == 0);
	if (base == VT_GCC_PA) { assert(off < VT_GCC_SIZE); return &gcc_regs[off / 4u]; }
	if (base == VT_TLMM_PA) { assert(off < VT_TLMM_SIZE); return &tlmm_regs[off / 4u]; }
	assert(base == VT_SE_PA && off < VT_SE_SIZE);
	return &se_regs[off / 4u];
}

static void
assert_se_clock_precondition(void)
{
	assert((gcc_regs[VT_GCC_VOTE / 4u] & VT_VOTES) == VT_VOTES);
	assert(vt_branch_ready(gcc_regs[VT_M_AHB_CBCR / 4u], true));
	assert(vt_branch_ready(gcc_regs[VT_S_AHB_CBCR / 4u], true));
	assert(vt_branch_ready(gcc_regs[VT_SE_CBCR / 4u], false));
}

static void
set_reply(void)
{
	memset(reply, 0, sizeof(reply));
	reply_size = expected;
	reply_position = 0;
	assert(expected <= sizeof(reply));
	if (last_command[0] == 0xfb) {
		assert(expected == 3 && last_command[1] == 0x20);
		reply[1] = model_id[0]; reply[2] = model_id[1];
	} else if (last_command[0] == 0xa7) {
		assert(expected == 209 && last_command[1] == 0 && last_command[2] == 0);
		reply[1] = 0xa5; reply[2] = 1;
		reply[17] = 0x84; reply[21] = 0x48;
		reply[81] = 0x7f; reply[82] = 0x0c;
		reply[83] = 0x9f; reply[84] = 0x05;
		reply[85] = 16; reply[86] = 36;
	} else if (last_command[0] == 0x87) {
		assert((expected - 1u) % 8u == 0);
		if (reset_pending) {
			reply[1] = 0x03;
			reset_pending = false;
		} else if (queue_position < queued) {
			unsigned n = expected - 1u;
			assert(n <= queued - queue_position);
			memcpy(reply + 1u, event_queue + queue_position, n);
			queue_position += n;
		}
	} else {
		assert(!"unexpected ST command");
	}
}

uint32_t
venus_test_mmio_read(vm_offset_t base, uint32_t off)
{
	if (base == VT_WRAP_PA) {
		assert_se_clock_precondition();
		assert(off == 4u);
		return 0x30000000u;
	}
	if (base == VT_SE_PA) {
		assert_se_clock_precondition();
		se_reads++;
		if (off == VT_RX_STATUS && opcode == VT_RX_ONLY && reply_position < reply_size) {
			if (corrupt_rx_count) { return 17u; }
			unsigned left = reply_size - reply_position;
			unsigned words = (left + 3u) / 4u;
			if (words > 16u) { return 16u; }
			unsigned valid = left % 4u;
			if (corrupt_rx_last && valid) { valid = 4u; }
			return words | VT_RX_LAST | (valid << 28);
		}
		if (off == VT_RX_FIFO) {
			uint32_t value = 0;
			assert(opcode == VT_RX_ONLY && reply_position < reply_size);
			for (unsigned b = 0; b < 4u && reply_position < reply_size; ++b) {
				value |= (uint32_t)reply[reply_position++] << (8u * b);
			}
			if (reply_position == reply_size) {
				se_regs[VT_M_IRQ / 4u] = VT_DONE | VT_RX_EVENTS;
				se_regs[VT_STATUS / 4u] = 0;
				se_regs[VT_RX_STATUS / 4u] = 0;
			}
			return value;
		}
	}
	return *reg_address(base, off);
}

void
venus_test_mmio_write(vm_offset_t base, uint32_t off, uint32_t value)
{
	writes++;
	if (base == VT_GCC_PA) {
		assert(off == VT_GCC_VOTE || off == VT_RCG_CFG || off == VT_RCG);
		if (off == VT_GCC_VOTE) {
			assert((value & ~(VT_VOTES)) == (gcc_regs[off / 4u] & ~(VT_VOTES)));
			gcc_regs[VT_M_AHB_CBCR / 4u] = VT_HWCG | VT_CLK_OFF;
			gcc_regs[VT_S_AHB_CBCR / 4u] = VT_HWCG | VT_CLK_OFF;
			gcc_regs[VT_SE_CBCR / 4u] = 1;
		}
		if (off == VT_RCG && !rcg_stall) { value &= ~VT_RCG_UPDATE; }
	} else if (base == VT_TLMM_PA) {
		unsigned pin = off / 0x1000u;
		assert((pin >= 48u && pin <= 51u && off % 0x1000u == 0) ||
		    (pin == 22u && vt.stage == 3 && vt.reset == 1));
		if (pin == 22u && off % 0x1000u == 4u && (value & VT_PIN_OUT)) {
			resets++;
			reset_pending = true;
		}
	} else {
		assert(base == VT_SE_PA);
		assert_se_clock_precondition();
		se_writes++;
		if (off == VT_M_IRQ_CLEAR) {
			se_regs[VT_M_IRQ / 4u] &= ~value;
		}
		if (off == VT_M_CTRL && value == VT_ABORT) {
			aborts++;
			se_regs[VT_STATUS / 4u] = 0;
			opcode = 0;
		}
		if (off == VT_M_CMD) {
			opcode = value >> VT_OPCODE_SHIFT;
			assert(opcode == VT_TX_ONLY || opcode == VT_RX_ONLY);
			expected = se_regs[(opcode == VT_TX_ONLY ? VT_SPI_TX_LEN : VT_SPI_RX_LEN) / 4u];
			position = 0;
			se_regs[VT_STATUS / 4u] = 1;
			se_regs[VT_M_IRQ / 4u] = opcode == VT_TX_ONLY ? VT_TX_EVENT : VT_RX_EVENTS;
			if (opcode == VT_RX_ONLY) { set_reply(); }
		}
		if (off == VT_TX_FIFO) {
			assert(opcode == VT_TX_ONLY && expected <= sizeof(last_command));
			for (unsigned b = 0; b < 4u && position < expected; ++b) {
				last_command[position++] = (uint8_t)(value >> (8u * b));
			}
			if (position == expected && !stall_tx) {
				se_regs[VT_M_IRQ / 4u] = VT_DONE | VT_TX_EVENT;
				se_regs[VT_STATUS / 4u] = 0;
				if (last_command[0] == 0xa0) {
					assert(expected == 3 && last_command[1] == 0 && last_command[2] == 1);
					scans++;
					const uint8_t healthy[] = {0x13,1,100,0x80,12,0,0,2,
					    0x23,1,110,0x20,13,0,0,1, 0x33,1,0,0,0,0,0,0};
					const uint8_t fault[] = {0x13,1,100,0x80,12,0,0,1,
					    0xf3,0,0,0,0,0,0,0};
					queued = scan_error ? sizeof(fault) : sizeof(healthy);
					memcpy(event_queue, scan_error ? fault : healthy, queued);
					queue_position = 0;
				}
			}
		}
	}
	*reg_address(base, off) = value;
}

vm_offset_t ml_io_map(vm_offset_t pa, vm_size_t size)
{
	assert((pa == VT_GCC_PA && size == VT_GCC_SIZE) ||
	    (pa == VT_TLMM_PA && size == VT_TLMM_SIZE) ||
	    (pa == VT_SE_PA && size == VT_SE_SIZE) ||
	    (pa == VT_WRAP_PA && size == VT_WRAP_SIZE));
	return pa;
}
void clock_interval_to_deadline(unsigned n, unsigned scale, uint64_t *d) { *d = now_ns + (uint64_t)n * scale; }
uint64_t mach_absolute_time(void) { return now_ns; }
int assert_wait_deadline(void *chan, int opts, uint64_t d) { (void)chan; (void)opts; sleep_deadline = d; return 0; }
void thread_block(void *cont) { (void)cont; if (sleep_deadline > now_ns) { now_ns = sleep_deadline; } }
void delay(unsigned us) { now_ns += (uint64_t)us * 1000u; }
thread_t current_thread(void) { return 1; }
void thread_deallocate(thread_t t) { (void)t; }
kern_return_t thread_terminate(thread_t t) { (void)t; terminated++; return 0; }
kern_return_t kernel_thread_start(void (*fn)(void *, wait_result_t), void *arg, thread_t *t)
{ (void)fn; (void)arg; thread_starts++; *t = 1; return 0; }
int PE_parse_boot_argn(const char *name, void *value, int size)
{
	assert(size == 4);
	if (!strcmp(name, "venus")) { memcpy(value, &boot_venus, 4); return 1; }
	if (!strcmp(name, "venustouch")) { memcpy(value, &boot_enabled, 4); return 1; }
	if (!strcmp(name, "venustouchstage") && boot_stage) { memcpy(value, &boot_stage, 4); return 1; }
	return 0;
}
int sweet_hid_touch_ready(void) { return now_ns >= hid_ready_at; }
void sweet_hid_touch(int slot, int down, int x, int y)
{
	assert(hid_count < sizeof(hid_events) / sizeof(hid_events[0]));
	hid_events[hid_count++] = (struct simulated_hid_event){slot, down, x, y};
}

static void
reset_model(unsigned stage, bool clocks_on)
{
	memset(&vt, 0, sizeof(vt)); memset(gcc_regs, 0, sizeof(gcc_regs));
	memset(tlmm_regs, 0, sizeof(tlmm_regs)); memset(se_regs, 0, sizeof(se_regs));
	now_ns = sleep_deadline = hid_ready_at = 0;
	se_reads = se_writes = writes = aborts = scans = resets = 0;
	thread_starts = terminated = hid_count = queued = queue_position = 0;
	opcode = expected = position = reply_size = reply_position = 0;
	stall_tx = corrupt_rx_count = corrupt_rx_last = rcg_stall = false;
	scan_error = reset_pending = false;
	boot_venus = boot_enabled = boot_stage = 0;
	model_id[0] = 0x36; model_id[1] = 0x40;
	vt.stage = stage; vt.start_delay = 20; vt.div = 4; vt.poll_ms = 100; vt.seconds = 30;
	gcc_regs[VT_GCC_VOTE / 4u] = 1u << 5; /* unrelated vote must survive */
	gcc_regs[VT_M_AHB_CBCR / 4u] = VT_CLK_OFF;
	gcc_regs[VT_S_AHB_CBCR / 4u] = VT_CLK_OFF;
	gcc_regs[VT_SE_CBCR / 4u] = VT_CLK_OFF;
	gcc_regs[VT_RCG_CFG / 4u] = 0x101; /* previous PLL parent */
	if (clocks_on) {
		gcc_regs[VT_GCC_VOTE / 4u] |= VT_VOTES;
		gcc_regs[VT_M_AHB_CBCR / 4u] = VT_CLK_OFF | VT_HWCG;
		gcc_regs[VT_S_AHB_CBCR / 4u] = VT_CLK_OFF | VT_HWCG;
		gcc_regs[VT_SE_CBCR / 4u] = 1;
	}
	se_regs[VT_FW_REV / 4u] = 0x101;
	se_regs[VT_HW0 / 4u] = se_regs[VT_HW1 / 4u] = (32u << 24) | (16u << 16);
	tlmm_regs[VT_PIN_CFG(22) / 4u] = VT_PIN_OE;
	tlmm_regs[VT_PIN_IO(22) / 4u] = VT_PIN_OUT;
	tlmm_regs[VT_PIN_CFG(132) / 4u] = VT_PIN_OE;
	tlmm_regs[VT_PIN_IO(132) / 4u] = VT_PIN_OUT;
	tlmm_regs[VT_PIN_IO(23) / 4u] = VT_PIN_IN;
}

static void
passed(const char *name)
{
	tests++;
	fprintf(stderr, "PASS %s\n", name);
}

int main(void)
{
	reset_model(1, false); vt_worker(NULL, 0);
	assert(writes == 0 && se_reads == 0 && terminated == 1); passed("stage1 clocks off: zero writes and no SE/WRAP access");
	reset_model(1, true); vt_worker(NULL, 0);
	assert(writes == 0 && se_reads > 0 && vt.transfers == 0); passed("stage1 readable clocks: snapshots without side effects");
	reset_model(2, false); vt_worker(NULL, 0);
	assert(vt.transfers == 6 && vt.id_valid && vt.sysinfo_valid && vt.reference_fw);
	assert(scans == 0 && resets == 0 && aborts == 0 && (gcc_regs[VT_GCC_VOTE / 4u] & (1u << 5)));
	assert(se_regs[VT_M_CLK_CFG / 4u] == 0x41 && vt.sysinfo[16] == 0x84);
	passed("stage2 exact FB/A7 phases and 209-byte RX across 16-word FIFO");
	reset_model(2, false); model_id[0] = 0x12; model_id[1] = 0x34; vt_worker(NULL, 0);
	assert(vt.id_valid && vt.sysinfo_valid && vt.transfers == 6 && scans == 0); passed("no compiled chip-ID whitelist");
	reset_model(2, true); se_regs[VT_FIFO_DISABLE / 4u] = 1; vt_worker(NULL, 0);
	assert(writes == 0 && vt.transfers == 0); passed("FIFO-disabled mode is refused despite nonzero FIFO depths");
	reset_model(2, true); se_regs[VT_FW_REV / 4u] = 0x201; vt_worker(NULL, 0);
	assert(writes == 0 && vt.transfers == 0); passed("non-SPI loaded protocol is not reprogrammed");
	reset_model(2, true); se_regs[VT_STATUS / 4u] = 1; vt_worker(NULL, 0);
	assert(writes == 0 && aborts == 0 && vt.transfers == 0); passed("busy pre-existing sequencer is not aborted or reconfigured");
	reset_model(2, false); gcc_regs[VT_RCG_DFS / 4u] = 1;
	for (unsigned i = 0; i < 8; ++i) { gcc_regs[VT_RCG_LEVEL(i) / 4u] = 0x601; }
	vt_worker(NULL, 0); assert(se_reads == 0 && se_writes == 0 && vt.transfers == 0); passed("DFS without existing XO level stops before SE access");
	reset_model(2, false); gcc_regs[VT_RCG_DFS / 4u] = 1;
	for (unsigned i = 0; i < 8; ++i) { gcc_regs[VT_RCG_LEVEL(i) / 4u] = 0x601; }
	gcc_regs[VT_RCG_LEVEL(3) / 4u] = 1; vt_worker(NULL, 0);
	assert(vt.clk_sel == 3 && se_regs[VT_CLK_SEL / 4u] == 3 && vt.transfers == 6); passed("DFS selects observed XO level without table writes");
	reset_model(2, false); rcg_stall = true; vt_worker(NULL, 0);
	assert(se_reads == 0 && se_writes == 0 && now_ns < 21000000000ull); passed("RCG timeout has finite deadline and no SE access");
	reset_model(2, false); stall_tx = true; vt_worker(NULL, 0);
	assert(aborts == 1 && vt.faulted && vt.transfers == 1 && now_ns < 21000000000ull); passed("stalled transfer aborts once and exits");
	reset_model(2, false); corrupt_rx_count = true; vt_worker(NULL, 0);
	assert(aborts == 1 && vt.faulted && vt.transfers == 2); passed("invalid RX word count cannot overrun the FIFO loop");
	reset_model(2, false); corrupt_rx_last = true; vt_worker(NULL, 0);
	assert(aborts == 1 && vt.faulted && vt.transfers == 2); passed("partial RX overlength rejected before out-of-bounds copy");
	reset_model(2, false); tlmm_regs[VT_PIN_IO(132) / 4u] = 0; vt_worker(NULL, 0);
	assert(writes == 0 && vt.transfers == 0 && resets == 0 && scans == 0 && tlmm_regs[VT_PIN_IO(132) / 4u] == 0); passed("known AVDD-off condition stops before any hardware write");
	reset_model(3, false); vt.reset = 1; hid_ready_at = 30000000000ull; vt_worker(NULL, 0);
	assert(scans == 1 && resets == 1 && hid_count == 3 && !vt.parser.active_mask);
	assert(hid_events[0].down == 1 && hid_events[0].x == 100 && hid_events[0].y == 200);
	assert(hid_events[1].down == 1 && hid_events[1].x == 110 && hid_events[1].y == 210 && hid_events[2].down == 0);
	assert(now_ns >= 60000000000ull && now_ns < 61000000000ull); passed("stage3 explicit reset, late HID, advertised FIFO tail and bounded session");
	reset_model(3, false); scan_error = true; vt_worker(NULL, 0);
	assert(hid_count == 2 && hid_events[0].down == 1 && hid_events[1].down == 0 && vt.batches == 1 && !vt.parser.active_mask);
	passed("controller error releases active contact and ends worker");
	reset_model(3, false); hid_ready_at = UINT64_MAX; vt_worker(NULL, 0);
	assert(scans == 0 && now_ns >= 140000000000ull && now_ns < 141000000000ull); passed("HID readiness waits at most120s without a scan command");
	reset_model(1, false); venus_touch_init(); assert(thread_starts == 0 && writes == 0);
	reset_model(1, false); boot_venus = boot_enabled = 1; venus_touch_init(); venus_touch_init();
	assert(thread_starts == 1 && vt.stage == 1 && vt.start_delay == 20); passed("default disabled, opt-in stage1, and single worker");
	fprintf(stderr, "%u transport contract tests passed\n", tests);
	return 0;
}
