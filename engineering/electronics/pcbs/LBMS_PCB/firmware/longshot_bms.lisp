; Project Longshot BMS - main script
; Hardware: VESC Express target "Longshot BMS" (ESP32-S3 + LTC6813)
;
; Upload from VESC Tool: VESC Dev Tools -> Lisp -> open this file -> Upload.
; Settings (balancing, charge limits, temperatures) are on the BMS
; configuration page in VESC Tool and read here with bms-get-param.
;
; Safety model:
; - Nothing here opens the discharge path. The script monitors, balances,
;   decides about charging and reports over CAN.
; - On the LBMS_PCB the C application (app/ls_app.c) owns the button, the
;   precharge, the alarm and its CAN frame, the charge switch, the display and
;   the SD log. They keep running if this script stops, except charging, which
;   ends 3 s after the last (bms-set-chg 1).
; - The C driver releases balancing if this script stops calling
;   bms-get-vcells for 3 s, never discharges a cell below 3.0 V, and the
;   LTC6813 itself drops all balancing ~2 s after the ESP32 stops talking.
; - Any fault (lost LTC communication, open sense wire, failed self test,
;   NTC fault) blocks charging and balancing until it clears.
; - A generator on the charge port may carry part of the flight load. While the
;   pack delivers current it cannot be charged, so only (chg-allowed) and lost
;   communication take the generator away then. The charge limits apply as soon
;   as the pack stops delivering.

;;; ------------------------------------------------------------------
;;; Pack and board settings - edit here
;;; ------------------------------------------------------------------

(def cell-num 14)             ; Series cells on C1..C14
(def batt-ah 58.5)            ; Capacity for coulomb counting [Ah] (9P x 6.5 Ah typical).
                              ; Replace by the measured capacity of the pack.
(def vesc-ids '())            ; CAN IDs of the motor controllers, e.g. '(10 11 12 13)
                              ; Used for current when i_measure_mode = VESC and to
                              ; keep the BMS awake while they are on the bus.
                              ; Needs CAN status message 4 enabled on the VESCs.
(def v-chg-detect 45.0)       ; Charge port voltage that means "charger present" [V]
(def v-empty 3.1)             ; Cell voltage for 0 % (voltage-based SoC)
(def v-full 4.2)              ; Cell voltage for 100 %
(def i-net 2.0)               ; Pack delivers at least this [A]: charge limits do not apply
(def i-into 0.5)              ; More than this into the pack [A]: temperature limits apply
(def i-rest 1.0)              ; Below this current [A] the voltage-based SoC is used
(def sleep-enabled true)      ; Allow deep sleep when idle
(def sleep-interval 60.0)     ; Deep sleep time between wake-ups [s]
(def can-wake-pin 17)         ; Bench target only: CAN RX pin wakes the BMS. -1 disables.
                              ; On the LBMS_PCB the transceiver is off during sleep. The
                              ; board wakes every sleep-interval and listens instead.
(def boot-awake-time 3.0)     ; Awake time after a wake-up with no activity [s]
(def open-wire-interval 30.0) ; Seconds between open wire checks, 0 disables
(def t-ntc-min -40.0)         ; NTC readings outside this range are sensor faults
(def t-ntc-max 120.0)

;;; ------------------------------------------------------------------
;;; State
;;; ------------------------------------------------------------------

(def t-boot 0)
(def soc -1.0)
(def vtot 0.0)
(def vchg 0.0)
(def iout 0.0)
(def c-min 0.0)
(def c-max 0.0)
(def t-min 25.0)
(def t-max 25.0)
(def temp-ic 25.0)
(def last-temps '())
(def charging false)
(def charge-on false)
(def chg-end-latch false)
(def chg-allowed true)
(def force-bal false)
(def bal-after-chg false)
(def is-balancing false)
(def bal-req '())
(def bal-ovr '())
(def faults '())
(def comm-err-cnt 0)
(def ow-timer 0.0)
(def ow-hits 0)
(def ow-last '())
(def sleep-timer 0.0)
(def activity-seen false)
(def save-timer 0.0)
(def has-isens false)
(def has-vchg false)
(def has-app false)           ; LBMS_PCB with the C application
(def alarm-level 0)           ; 0 ok, 1 warning, 2 land now
(def sleep-ask 0.0)

;;; ------------------------------------------------------------------
;;; Persistent counters
;;; ------------------------------------------------------------------

; Format: (label . (offset type))
(def eeprom-addrs '(
        (ver-code    . (0 i))
        (ah-cnt      . (1 f))
        (wh-cnt      . (2 f))
        (ah-chg-tot  . (3 f))
        (wh-chg-tot  . (4 f))
        (ah-dis-tot  . (5 f))
        (wh-dis-tot  . (6 f))
        (i-ofs       . (7 f))
))

(def settings-version 1001i32)

(defun read-setting (name)
    (let (
            (addr (first (assoc eeprom-addrs name)))
            (type (second (assoc eeprom-addrs name)))
        )
        (cond
            ((eq type 'i) (eeprom-read-i addr))
            ((eq type 'f) (eeprom-read-f addr))
)))

(defun write-setting (name val)
    (let (
            (addr (first (assoc eeprom-addrs name)))
            (type (second (assoc eeprom-addrs name)))
        )
        (cond
            ((eq type 'i) (eeprom-store-i addr val))
            ((eq type 'f) (eeprom-store-f addr val))
)))

(defun restore-settings () {
        (write-setting 'ah-cnt 0.0)
        (write-setting 'wh-cnt 0.0)
        (write-setting 'ah-chg-tot 0.0)
        (write-setting 'wh-chg-tot 0.0)
        (write-setting 'ah-dis-tot 0.0)
        (write-setting 'wh-dis-tot 0.0)
        (write-setting 'i-ofs 0.0)
        (write-setting 'ver-code settings-version)
})

(defun save-settings () {
        (write-setting 'ah-cnt ah-cnt)
        (write-setting 'wh-cnt wh-cnt)
        (write-setting 'ah-chg-tot ah-chg-tot)
        (write-setting 'wh-chg-tot wh-chg-tot)
        (write-setting 'ah-dis-tot ah-dis-tot)
        (write-setting 'wh-dis-tot wh-dis-tot)
})

(defun load-settings () {
        (if (not-eq (read-setting 'ver-code) settings-version) (restore-settings))
        (def ah-cnt (read-setting 'ah-cnt))
        (def wh-cnt (read-setting 'wh-cnt))
        (def ah-chg-tot (read-setting 'ah-chg-tot))
        (def wh-chg-tot (read-setting 'wh-chg-tot))
        (def ah-dis-tot (read-setting 'ah-dis-tot))
        (def wh-dis-tot (read-setting 'wh-dis-tot))
        (bms-set-current-offset (read-setting 'i-ofs))
})

;;; ------------------------------------------------------------------
;;; Helpers
;;; ------------------------------------------------------------------

; Time wrappers (redefined by the host test harness)
(defun now () (systime))
(defun since (t0) (secs-since t0))

(defun lpf (val sample tc) (- val (* tc (- val sample))))

(defun clamp (n lo hi) (if (< n lo) lo (if (> n hi) hi n)))

(defun list-min (l) (ix (sort < l) 0))
(defun list-max (l) (ix (sort < l) -1))

(defun soc-from-v (v) (clamp (/ (- v v-empty) (- v-full v-empty)) 0.0 1.0))

(defun is-connected () (or (connected-wifi) (connected-usb) (connected-ble)))

(defun vesc-active ()
    (let ((active false))
        {
            (loopforeach id vesc-ids {
                    (var age (can-msg-age id 1))
                    (if (and age (< age 1.0)) (setq active true))
            })
            active
        }
))

(defun get-current ()
    (if (= (bms-get-param 'i_measure_mode) 1)
        (if vesc-ids
            (apply + (map (fn (id) (canget-current-in id)) vesc-ids))
            0.0
        )
        (bms-get-current)
))

(defun has-fault (f) (if (filter (fn (x) (eq x f)) faults) true false))

(defun add-fault (f)
    (if (not (has-fault f)) {
            (setq faults (cons f faults))
            (print (str-merge "BMS fault: " (to-str f)))
}))

(defun clear-fault (f)
    (if (has-fault f) {
            (setq faults (filter (fn (x) (not-eq x f)) faults))
            (print (str-merge "BMS fault cleared: " (to-str f)))
}))

(defun status-string ()
    (cond
        ((= alarm-level 2) "ALARM, land now")
        (faults (str-merge "fault " (to-str faults)))
        ((and charging is-balancing) "charging, balancing")
        (charging "charging")
        (is-balancing "balancing")
        ((= alarm-level 1) "warning")
        (true "ok")
))

(defun release-all () {
        (looprange i 0 cell-num {
                (bms-set-bal i 0)
                (setix bal-req i false)
        })
        (setq is-balancing false)
        (bms-set-chg 0)
        (setq charge-on false)
})

; Number of balance channels allowed at board/cell temperature tc
(defun bal-ch-limit (tc) {
        (var ch-max (bms-get-param 'max_bal_ch))
        (var t-start (bms-get-param 't_bal_lim_start))
        (var t-end (bms-get-param 't_bal_lim_end))
        (cond
            ((<= tc t-start) ch-max)
            ((>= tc t-end) 0)
            (true (to-i (floor (* ch-max (/ (- t-end tc) (- t-end t-start))))))
        )
})

;;; ------------------------------------------------------------------
;;; Event handling (VESC Tool BMS page and CAN commands)
;;; ------------------------------------------------------------------

(defun on-chg-allow (allow) (setq chg-allowed (= allow 1)))

(defun on-reset-cnt (ah wh) {
        (if (= ah 1) (setq ah-cnt 0.0))
        (if (= wh 1) (setq wh-cnt 0.0))
        (save-settings)
})

(defun on-force-bal (v) (setq force-bal (= v 1)))

; ovr: 0 = automatic, 1 = force off, 2 = force on
(defun on-bal-ovr (cell ovr)
    (if (and (>= cell 0) (< cell cell-num))
        (setix bal-ovr cell ovr)
))

(defun zero-current-offset ()
    (if has-isens {
            (var sum 0.0)
            (looprange i 0 20 {
                    (setq sum (+ sum (bms-get-current-raw)))
                    (sleep 0.1)
            })
            (var ofs (/ sum 20.0))
            (bms-set-current-offset ofs)
            (write-setting 'i-ofs ofs)
            (print (str-from-n (* ofs 1000.0) "Current offset: %.2f mV"))
}))

(defun event-handler ()
    (loopwhile t
        (recv
            ((event-bms-chg-allow (? allow)) (on-chg-allow allow))
            ((event-bms-reset-cnt (? ah) (? wh)) (on-reset-cnt ah wh))
            ((event-bms-force-bal (? v)) (on-force-bal v))
            ((event-bms-bal-ovr (? c) (? o)) (on-bal-ovr c o))
            (event-bms-zero-ofs (zero-current-offset))
            (_ nil)
)))

;;; ------------------------------------------------------------------
;;; Sleep
;;; ------------------------------------------------------------------

(defun go-to-sleep () {
        (save-settings)
        (release-all)
        (bms-sleep)
        (if (>= can-wake-pin 0) (sleep-config-wakeup-pin can-wake-pin 0))
        ; Sleep longer when nearly empty to save the pack
        (sleep-deep (if (and (>= soc 0.0) (< soc 0.05)) (* sleep-interval 5.0) sleep-interval))
})

; LBMS_PCB: the C code refuses while the main switch is on or during use. Ask
; once per second, and store the counters only when sleep is certain.
(defun app-sleep (dt) {
        (setq sleep-ask (+ sleep-ask dt))
        (if (> sleep-ask 1.0) {
                (setq sleep-ask 0.0)
                (var con (if (is-connected) 1 0))
                (if (bms-app-sleep 0.0 con) {
                        (save-settings)
                        (release-all)
                        (bms-app-sleep
                            (if (and (>= soc 0.0) (< soc 0.05)) (* sleep-interval 5.0) sleep-interval)
                            con)
                })
        })
})

;;; ------------------------------------------------------------------
;;; One control step
;;; ------------------------------------------------------------------

(defun handle-comm-loss () {
        (setq comm-err-cnt (+ comm-err-cnt 1))
        (if (> comm-err-cnt 20) {
                ; About 2 s without valid cell data
                (add-fault 'comm)
                (release-all)
                (set-bms-val 'bms-status (status-string))
                (send-bms-can)
                (bms-init)
                (setq comm-err-cnt 0)
        })
})

(defun update-temps () {
        (var temps (bms-get-temps))
        (if temps (setq last-temps temps))
        (if last-temps {
                (setq t-min (list-min last-temps))
                (setq t-max (list-max last-temps))
                (if (or (< t-min t-ntc-min) (> t-max t-ntc-max))
                    (add-fault 'ntc)
                    (clear-fault 'ntc)
                )
        })
        (setq temp-ic (bms-get-temp-ic))
})

(defun update-soc-and-counters (dt) {
        (var soc-v (soc-from-v c-min))
        (cond
            ((< soc 0.0) (setq soc soc-v))
            ((< (abs iout) i-rest)
                (setq soc (lpf soc soc-v (* 100.0 (bms-get-param 'soc_filter_const)))))
            (true
                (setq soc (clamp (- soc (/ (* iout dt) (* batt-ah 3600.0))) 0.0 1.0)))
        )

        (if (> (abs iout) (bms-get-param 'min_current_ah_wh_cnt)) {
                (var ah (* iout (/ dt 3600.0)))
                (var wh (* ah vtot))
                (setq ah-cnt (+ ah-cnt ah))
                (setq wh-cnt (+ wh-cnt wh))
                (if (> iout 0.0)
                    {
                        (setq ah-dis-tot (+ ah-dis-tot ah))
                        (setq wh-dis-tot (+ wh-dis-tot wh))
                    }
                    {
                        (setq ah-chg-tot (- ah-chg-tot ah))
                        (setq wh-chg-tot (- wh-chg-tot wh))
                    }
                )
        })
})

(defun report (v-cells) {
        (looprange i 0 cell-num {
                (set-bms-val 'bms-v-cell i (ix v-cells i))
                (set-bms-val 'bms-bal-state i (bms-get-bal i))
        })
        (var n 0)
        (loopforeach tc last-temps {
                (set-bms-val 'bms-temps-adc n tc)
                (setq n (+ n 1))
        })
        (set-bms-val 'bms-v-tot vtot)
        (set-bms-val 'bms-v-charge vchg)
        (set-bms-val 'bms-i-in iout)
        (set-bms-val 'bms-i-in-ic iout)
        (set-bms-val 'bms-temp-ic temp-ic)
        (set-bms-val 'bms-temp-cell-max t-max)
        (set-bms-val 'bms-v-cell-min c-min)
        (set-bms-val 'bms-v-cell-max c-max)
        (set-bms-val 'bms-soc soc)
        (set-bms-val 'bms-soh 1.0)
        (set-bms-val 'bms-ah-cnt ah-cnt)
        (set-bms-val 'bms-wh-cnt wh-cnt)
        (set-bms-val 'bms-ah-cnt-chg-total ah-chg-tot)
        (set-bms-val 'bms-wh-cnt-chg-total wh-chg-tot)
        (set-bms-val 'bms-ah-cnt-dis-total ah-dis-tot)
        (set-bms-val 'bms-wh-cnt-dis-total wh-dis-tot)
        (setq alarm-level (bms-app-state soc (if is-balancing 1 0)))
        (set-bms-val 'bms-status (status-string))
        (send-bms-can)
})

(defun charge-control () {
        (var t-ok (if (= (bms-get-param 't_charge_mon_en) 1)
                (and (< t-max (bms-get-param 't_charge_max)) (> t-min (bms-get-param 't_charge_min)))
                true
        ))

        ; Hysteresis: stop at vc_charge_end, restart below vc_charge_start
        (if (> c-max (bms-get-param 'vc_charge_end)) (setq chg-end-latch true))
        (if (< c-max (bms-get-param 'vc_charge_start)) (setq chg-end-latch false))

        ; Temperature: needed to start, and to go on while current flows into
        ; the pack. iout is positive while the pack delivers.
        (var t-pass (or t-ok (and charge-on (>= iout (- i-into)))))

        (setq charge-on (and
                chg-allowed
                (not (has-fault 'comm))
                (or
                    (>= iout i-net)
                    (and
                        (not faults)
                        t-pass
                        (> c-min (bms-get-param 'vc_charge_min))
                        (not chg-end-latch)
                    )
                )
        ))

        (bms-set-chg (if charge-on 1 0))
})

(defun balance-control (cells-sorted) {
        (var mode (bms-get-param 'balance_mode))
        (var i-max (bms-get-param 'balance_max_current))

        ; Mode 2: keep balancing after the charger is removed until the pack
        ; is balanced or a discharge current shows up
        (if charging (setq bal-after-chg true))
        (if (> iout i-max) (setq bal-after-chg false))

        (var bal-want (cond
                ((= mode 0) false)
                ((= mode 1) charging)
                ((= mode 2) (or charging bal-after-chg))
                (true true)
        ))
        (if force-bal (setq bal-want true))

        (var bal-ok (and
                bal-want
                (not faults)
                (< (* (abs iout) (if is-balancing 0.8 1.0)) i-max)
                (> c-min (bms-get-param 'vc_balance_min))
        ))

        ; Channel limit from the hotter of the cells and the LTC6813 die
        (var ch-lim (bal-ch-limit (if (> temp-ic t-max) temp-ic t-max)))
        (var v-start (bms-get-param 'vc_balance_start))
        (var v-end (bms-get-param 'vc_balance_end))
        (var cnt 0)

        ; cells-sorted is ordered by voltage, highest first, so the highest
        ; cells get the limited channels
        (loopforeach c cells-sorted {
                (var i (first c))
                (var dv (- (second c) c-min))
                (var want (ix bal-req i))
                (if (> dv v-start) (setq want true))
                (if (< dv v-end) (setq want false))
                (if (not bal-ok) (setq want false))
                (if (and want (>= cnt ch-lim)) (setq want false))
                (var ovr (ix bal-ovr i))
                (if (= ovr 1) (setq want false))
                (if (and (= ovr 2) (not faults)) (setq want true))
                (if want (setq cnt (+ cnt 1)))
                (setix bal-req i want)
                (bms-set-bal i (if want 1 0))
        })

        (setq is-balancing (> cnt 0))

        ; Balanced after charging: end the post-charge window
        (if (and bal-after-chg (not charging) (not is-balancing) (< (- c-max c-min) v-end))
            (setq bal-after-chg false))
})

(defun open-wire-check (dt)
    (if (> open-wire-interval 0.0) {
            (setq ow-timer (+ ow-timer dt))
            (if (> ow-timer open-wire-interval) {
                    (setq ow-timer 0.0)
                    (var ow (bms-open-wire))
                    (cond
                        ((eq ow -1) nil) ; Communication error, handled by the comm check
                        (ow {
                                ; Require two hits in a row before flagging
                                (setq ow-hits (+ ow-hits 1))
                                (setq ow-last ow)
                                (if (and (>= ow-hits 2) (not (has-fault 'open-wire))) {
                                        (add-fault 'open-wire)
                                        (print (str-merge "Open sense wire(s):"
                                                (apply str-merge (map (fn (c) (str-merge " C" (to-str c))) ow))))
                                })
                                ; Re-check soon instead of waiting a full interval
                                (setq ow-timer (- open-wire-interval 1.0))
                        })
                        (true {
                                (setq ow-hits 0)
                                (setq ow-last '())
                                (clear-fault 'open-wire)
                        })
                    )
            })
}))

(defun sleep-control (dt) {
        (var active (or
                is-balancing
                charging
                (> (abs iout) (bms-get-param 'min_current_sleep))
                (is-connected)
                (vesc-active)
        ))

        (if active {
                (setq sleep-timer 0.0)
                (setq activity-seen true)
            }
            (setq sleep-timer (+ sleep-timer dt))
        )

        ; After a wake-up without activity go back to sleep quickly. Once
        ; something happened, wait for the configured timeout.
        (var t-sleep (if activity-seen
                (/ (bms-get-param 'sleep_timeout_reset_ms) 1000.0)
                boot-awake-time
        ))

        (if (and sleep-enabled (> sleep-timer t-sleep) (> (since t-boot) boot-awake-time))
            (if has-app
                (app-sleep dt)
                (go-to-sleep)))
})

(defun bms-step (dt) {
        (var v-cells (bms-get-vcells))

        (if (not v-cells)
            (handle-comm-loss)
            {
                (setq comm-err-cnt 0)
                (clear-fault 'comm)

                (update-temps)

                (setq vtot (apply + v-cells))
                (setq iout (get-current))
                (setq vchg (bms-get-vchg))

                ; Cells as (index voltage), highest voltage first
                (var cells-sorted (sort (fn (x y) (> (second x) (second y)))
                        (map (fn (i) (list i (ix v-cells i))) (range cell-num))))
                (setq c-max (second (ix cells-sorted 0)))
                (setq c-min (second (ix cells-sorted -1)))

                ; On the LBMS_PCB the port reads pack voltage while the charge
                ; switch is closed. The C code finds out if a charger is there.
                (setq charging (or
                        (if has-app (bms-charging) (and has-vchg (> vchg v-chg-detect)))
                        (and has-isens (< iout (- (bms-get-param 'min_charge_current))))
                ))

                (update-soc-and-counters dt)
                (open-wire-check dt)
                (charge-control)
                (balance-control cells-sorted)
                (report v-cells)

                (setq save-timer (+ save-timer dt))
                (if (> save-timer 600.0) {
                        (setq save-timer 0.0)
                        (save-settings)
                })

                (sleep-control dt)
            }
        )
})

;;; ------------------------------------------------------------------
;;; Start
;;; ------------------------------------------------------------------

(defun main-thd () {
        (var t-last (now))
        (loopwhile t {
                (var dt (since t-last))
                (setq t-last (now))
                (bms-step dt)
                (sleep 0.1)
        })
})

(defun bms-setup () {
        (bms-set-cells cell-num)
        (setq bal-req (map (fn (x) false) (range cell-num)))
        (setq bal-ovr (map (fn (x) 0) (range cell-num)))

        (loopwhile (not (bms-init)) {
                (print "LTC6813 not responding, retrying")
                (sleep 1.0)
        })

        (setq t-boot (now))
        (setq has-isens (bms-has-current-sensor))
        (setq has-vchg (bms-has-vchg))
        (setq has-app (bms-has-app))

        (if (not (bms-self-test)) (add-fault 'self-test))

        (load-settings)

        (set-bms-val 'bms-cell-num cell-num)
        (setq last-temps (bms-get-temps))
        (set-bms-val 'bms-temp-adc-num (if last-temps (length last-temps) 0))
        (set-bms-val 'bms-can-id (can-local-id))
})

(defun start-bms () {
        (bms-setup)

        (event-register-handler (spawn event-handler))
        (event-enable 'event-bms-chg-allow)
        (event-enable 'event-bms-bal-ovr)
        (event-enable 'event-bms-reset-cnt)
        (event-enable 'event-bms-force-bal)
        (event-enable 'event-bms-zero-ofs)

        (loopwhile t {
                (spawn-trap "main-thd" main-thd)
                (recv
                    ((exit-error (? tid) (? e)) {
                            (print (str-merge "BMS thread error: " (to-str e)))
                            (release-all)
                            (loopwhile (not (bms-init)) (sleep 1.0))
                    })
                    ((exit-ok (? tid) (? v)) nil)
                )
                (sleep 1.0)
        })
})

(start-bms)
