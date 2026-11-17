#!/usr/bin/env python3
"""Desfaz o que o codigo de recompensa do Titulo (intro.c: titleProcessCmd) grava no PIUNX2.INI da maquina.

Campos zerados (Nx2Option.m_Stat, so os que o codigo escreve):
  bmUnlock[256], iWMChallenge[1024], bWMBarricadeClear[16], bWMEventClear[43..127] (REWARD_CLR_MISSION_BASE = 43),
  g_MileageTotal (o codigo so sobe o minimo para 400000/1600000; o valor anterior nao e recuperavel -> 0).
Nada mais e tocado (idioma, creditos, moedas, recordes...). Recalcula o Adler-32 (_ident ate antes de _chksum).
Faz backup <arquivo>.bak_reward antes de gravar. Uso: reset_reward_code.py [caminho] [--dry-run]
"""
import argparse, shutil, struct, sys

SIZE = 31832
STAT = 1340            # offset de m_Stat em Nx2Option (pack 1)
OFF_MILEAGE_TOTAL = 1063
BM_UNLOCK, N_UNLOCK = STAT + 128, 256
WM_CHALLENGE, N_MISSION = STAT + 5504, 1024
BARRICADE, N_BARI = STAT + 9600, 16
EVENT_CLEAR, N_EVENT, EVENT_BASE = STAT + 9616, 128, 43


def adler32(b):
    a, c = 1, 0
    for x in b:
        a = (a + x) % 65521
        c = (c + a) % 65521
    return (c << 16) | a


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path", nargs="?", default=r"E:\20_nx2\game\save\PIUNX2.INI")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()
    d = bytearray(open(a.path, "rb").read())
    if len(d) != SIZE:
        sys.exit("tamanho %d != %d: nao e um PIUNX2.INI do NX2" % (len(d), SIZE))
    if struct.unpack_from("<I", d, 0)[0] != 0x3032584E:
        sys.exit("identificador 'NX20' ausente")
    old = struct.unpack_from("<I", d, SIZE - 4)[0]
    if old != adler32(d[:SIZE - 4]):
        sys.exit("checksum atual invalido (arquivo ja corrompido?), nada alterado")

    n_unlock = sum(1 for b in d[BM_UNLOCK:BM_UNLOCK + N_UNLOCK] if b)
    n_chal = sum(1 for i in range(N_MISSION) if struct.unpack_from("<i", d, WM_CHALLENGE + 4 * i)[0])
    n_bari = sum(1 for b in d[BARRICADE:BARRICADE + N_BARI] if b)
    n_evt = sum(1 for b in d[EVENT_CLEAR + EVENT_BASE:EVENT_CLEAR + N_EVENT] if b)
    mil = struct.unpack_from("<i", d, OFF_MILEAGE_TOTAL)[0]
    print("bmUnlock: %d | iWMChallenge: %d | barricadas: %d | eventClear[43..]: %d | g_MileageTotal: %d"
          % (n_unlock, n_chal, n_bari, n_evt, mil))
    if a.dry_run:
        print("--dry-run: nada gravado")
        return

    shutil.copyfile(a.path, a.path + ".bak_reward")
    d[BM_UNLOCK:BM_UNLOCK + N_UNLOCK] = bytes(N_UNLOCK)
    d[WM_CHALLENGE:WM_CHALLENGE + 4 * N_MISSION] = bytes(4 * N_MISSION)
    d[BARRICADE:BARRICADE + N_BARI] = bytes(N_BARI)
    d[EVENT_CLEAR + EVENT_BASE:EVENT_CLEAR + N_EVENT] = bytes(N_EVENT - EVENT_BASE)
    struct.pack_into("<i", d, OFF_MILEAGE_TOTAL, 0)
    struct.pack_into("<I", d, SIZE - 4, adler32(d[:SIZE - 4]))
    open(a.path, "wb").write(d)
    print("ok: gravado (backup em %s.bak_reward)" % a.path)


if __name__ == "__main__":
    main()
