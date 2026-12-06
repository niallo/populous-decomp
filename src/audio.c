#include "populous.h"

short setsound();
void close_channels();

short PlaySound(snd_id, chan)
unsigned short snd_id;
unsigned short chan;
{
    register struct s_sound *snd;
    register struct s_ioaudio *ioa;

    if (snd_id >= no_sounds || chan > 3)
        return 0;
    snd = &drumkit[snd_id];
    ioa = ioas[chan];
    if (!CheckIO(ioa) && snd->volume < Soundpri[chan])
        return 0;
    AbortIO(ioa);
    Soundpri[chan] = snd->volume;
    if (setsound(ioa, snd, 0L, 1)) {
        BeginIO(ioa);
        if (snd->cycles) {
            setsound(ioa, snd, sams[snd->sample_idx].repeat_off, snd->cycles);
            BeginIO(ioa);
        }
    }
}

short setsound(ioa, snd, offset, cycles)
struct s_ioaudio *ioa;
struct s_sound *snd;
long offset;
short cycles;
{
    ioa->ioa_Period = snd->period;
    ioa->ioa_Volume = snd->volume;
    ioa->ioa_Length = (unsigned long)snd->length - offset;
    ioa->ioa_Cycles = cycles;
    ioa->io_Flags = 0x10;
    ioa->io_Command = 3;
    return (ioa->ioa_Data = (unsigned char *)(sams[snd->sample_idx].data + offset)) ? 1 : 0;
}

void PlayMeas()
{
    PlaySound(curmeas[curbeat] - 'A', 0);
    PlaySound((curmeas + curbeat)[64] - 'A', 1);
    PlaySound((curmeas + curbeat)[128] - 'A', 2);
    PlaySound((curmeas + curbeat++)[192] - 'A', 3);
    if (measln[sequn[curseq].meas] == curbeat) {
        curtime++;
        curbeat = 0;
        if (curtime >= sequn[curseq].count) {
            curseq++;
            if (curseq == seqlen)
                curseq = 0;
        }
        curmeas = measures + (unsigned short)(sequn[curseq].meas << 8);
    }
}

void free_all_sounds()
{
    short i;

    i = 0;
    do {
        AbortIO(ioas[i]);
    } while (++i < 4);
    if (measures)
        FreeMem(measures, 0x1000L);
    if (all_sample)
        FreeMem(all_sample, all_sample_length);
    if (drumkit)
        FreeMem(drumkit, (unsigned long)(unsigned short)(no_sounds << 3));
    measures = 0;
    all_sample = 0;
    drumkit = 0;
}

short open_channels()
{
    unsigned short i;
    void *port;

    i = 0;
    do {
        if ((ioas[i] = (struct s_ioaudio *)AllocMem(0x44L, 0x10001L)) == 0)
            goto fail;
        allocationMap = 1 << i;
        ioas[i]->ln_Pri = 127;
        if ((port = CreatePort(PortName, 0L)) == 0)
            goto fail;
        ioas[i]->mn_ReplyPort = port;
        ioas[i]->ioa_Data = &allocationMap;
        ioas[i]->ioa_Length = 1L;
        if (OpenDevice("audio.device", 0L, ioas[i], 0L))
            goto fail;
        else
            continue;
fail:
        close_channels();
        return 0;
    } while (++i != 4);
    return 1;
}

void close_channels()
{
    short i;

    i = 0;
    do {
        if (ioas[i]) {
            if (ioas[i]->mn_ReplyPort) {
                DeletePort(ioas[i]->mn_ReplyPort);
                if (ioas[i]->io_Device)
                    CloseDevice(ioas[i]);
            }
            FreeMem(ioas[i], 0x44L);
            ioas[i] = 0;
        }
    } while (++i != 4);
}

short load_sound(name)
char *name;
{
    long fh;
    long i;
    long ptr;
    short no_sams;

    if ((fh = Open(name, 1005L)) == 0)
        return -1;
    Read(fh, measln, 128L);
    Read(fh, &seqlen, 2L);
    Read(fh, sequn, (unsigned long)(unsigned short)(seqlen << 2));
    Read(fh, &measure_length, 4L);
    if ((measures = (unsigned char *)AllocMem(0x1000L, 0L)) == 0)
        goto fail;
    Read(fh, measures, 0x1000L);
    if (measure_length > 0x1000L)
        Seek(fh, measure_length - 0x1000L, 0L);
    Read(fh, &no_sounds, 2L);
    if ((drumkit = (struct s_sound *)AllocMem((unsigned long)(unsigned short)(no_sounds << 3), 0L)) == 0)
        goto fail;
    Read(fh, drumkit, (unsigned long)(unsigned short)(no_sounds << 3));
    Read(fh, &no_sams, 2L);
    Read(fh, sams, (unsigned long)(unsigned short)(no_sams << 3));
    Read(fh, &all_sample_length, 4L);
    if ((all_sample = (unsigned char *)AllocMem(all_sample_length, 2L)) == 0)
        goto fail;
    Read(fh, all_sample, all_sample_length);
    ptr = (long)all_sample;
    for (i = 0; i < no_sams; i++) {
        sams[i].data = ptr;
        ptr += sams[i].length;
    }
    curmeas = measures + (unsigned short)(sequn[0].meas << 8);
    curtime = 0;
    curseq = 0;
    curbeat = 0;
    Soundpri[0] = Soundpri[1] = Soundpri[2] = Soundpri[3] = 0;
    Read(fh, &no_sams, 2L);
    Close(fh);
    return 0;
fail:
    Close(fh);
    return -1;
}

void kill_effect(first, last)
short first, last;
{
    short i;

    for (i = first; i < last; i++)
        AbortIO(ioas[i]);
}

short check_effect(chan)
short chan;
{
    return CheckIO(ioas[chan]);
}
