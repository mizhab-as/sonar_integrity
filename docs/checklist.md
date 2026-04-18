# Final Checklist

## Hardware
- [ ] All smoke tests passed individually
- [ ] Full sketch boots to green ready state
- [ ] SIM has balance and can send test SMS
- [ ] SMS arrives within 15 seconds
- [ ] Servo physically latches at 90 degrees
- [ ] NeoPixel ring is bright and visible
- [ ] Power bank tested for 4+ hour runtime
- [ ] Internal cables are tied and stable

## Software
- [ ] Threshold tuning done for silence, SOS, prying, VOC
- [ ] Phone number updated in firmware with country code
- [ ] Serial JSON logs cleanly every 200 ms
- [ ] Dashboard open and readable on laptop

## Rehearsal
- [ ] Stage 1, 2, 3 each tested end-to-end
- [ ] Full demo within 4 minutes
- [ ] Operator and speaker roles fixed

## Contingencies
- [ ] Backup alert channel prepared if GSM fails
- [ ] VOC threshold fallback values prepared
- [ ] FFT fallback plan ready (amplitude-only classification)
