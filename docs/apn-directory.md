# APN Internet della SIM

**jacceOS 0.5e** include una [tabella locale](../src/modem/ApnDirectoryData.inc) per configurare il punto di accesso Internet del T-Deck MAX con A7682E. La tabella riguarda il contesto dati 1. I profili IMS, MMS e il centro servizi SMS restano separati. La disponibilità di VoLTE dipende anche dalla SIM, dall’offerta, dal modem e dalla rete.

## Scegliere l’APN

Apri **Impostazioni → Connessioni → Cellulare → Dati cellulare → Punto di accesso**. Controlla **APN Internet** e **PDP 1**.

Per cambiare l’APN, termina le chiamate e attendi la fine delle operazioni sulla SIM. In **Cellulare → Servizi cellulari** scegli **Voce e SMS** e attendi la chiusura del collegamento dati. Torna a **Dati cellulare → Punto di accesso** per scegliere come procedere.

- **Ricontrolla APN** ripete la selezione automatica. Se la scelta resta ambigua, verifica l’APN Internet con il fornitore della SIM.
- **APN manuale** accetta al massimo 62 caratteri tra lettere ASCII, cifre, punti e trattini. Inserisci il nome del punto di accesso, scegli **Salva** e conferma. Evita credenziali, indirizzi web e nomi di servizi riservati.
- **PROTETTO** indica che il firmware conserva i parametri presenti. Se l’offerta richiede autenticazione o parametri particolari, consulta il fornitore.

Il cambio può riavviare la radio e interrompere temporaneamente il servizio. Il modem può conservare il nuovo profilo anche se reinstalli jacceOS. Dopo il riaggancio controlla **Cellulare → Diagnostica**. Riattiva i servizi dati scelti e verifica il [collegamento dati e la registrazione IMS](T-Deck-MAX.md#apn-internet-e-registrazione-ims) separatamente.

## IPv4 per PPP

Il MAX parte con IPv4 e IPv6. Se riceve almeno 32 risposte IPCP negative valide in meno di 3 secondi, attende almeno 10 secondi per la registrazione IMS e le operazioni in corso. Può provare automaticamente IPv4 una sola volta per avvio, sulla rete di origine, se i dati sono ancora richiesti e il modem conferma che IMS è disconnesso. Un normale timeout non attiva la procedura.

Il MAX ricontrolla il profilo Internet e la linea prima di sospendere la radio. Il cambio rende temporaneamente indisponibili chiamate e SMS e può influire su IPv6 e VoLTE. Il contesto IMS è separato e resta invariato. Se il controllo non riesce, consulta la diagnostica prima di modificare il profilo.

Per scegliere manualmente, disattiva i dati mobili. In **Cellulare → Dati cellulare** apri **Punto di accesso**, poi **IPv4 per PPP**. Conferma solo se puoi interrompere la rete. Per tornare alla modalità predefinita, disattiva i dati e scegli **Ricontrolla APN**.

Il firmware conserva l’APN Internet della SIM e modifica soltanto un profilo semplice. Prima della scrittura lo rilegge a radio scollegata, poi controlla il risultato e verifica che la SIM sia la stessa. Un’impronta salvata in memoria non volatile consente di mantenere il profilo IPv4 autorizzato per quella SIM. Il passaggio a un’altra SIM richiede una nuova selezione.

## Come funziona la ricerca

La funzione [`jacce::modem::apn::lookup(home, spn)`](../src/modem/ApnDirectory.h) cerca il codice della rete di origine della SIM (PLMN). Il codice comprende le tre cifre del paese (MCC) e le due o tre dell’operatore (MNC). Conserva gli zeri iniziali. Se la lunghezza esatta del MNC è ignota, il chiamante passa una stringa vuota. La rete visitata in roaming resta esclusa.

Il nome del fornitore (SPN) deve coincidere per intero, salvo maiuscole ASCII e spazi esterni. Uno SPN vuoto può corrispondere a una riga senza nome. Uno SPN presente e sconosciuto restituisce una stringa vuota anche se esiste una riga per il solo PLMN.

La tabella contiene **844 coppie PLMN e SPN**, 420 PLMN distinti, di cui 10 italiani, e 125 MCC. Per 327 PLMN è disponibile anche una voce senza SPN. La copertura è parziale e il numero di MCC non corrisponde al numero di paesi.

## Quando serve un APN manuale

Il codice numerico della rete può essere condiviso da più fornitori. Controlla il profilo attivo in **Dati cellulare → Punto di accesso** prima di sostituirlo.

| Dati disponibili sulla SIM | Scelta del profilo |
| --- | --- |
| Codice di rete e nome del fornitore riconosciuti | La tabella usa la corrispondenza completa. |
| Solo codice di rete | La ricerca automatica richiede un profilo univoco senza vincoli aggiuntivi. |
| Nome sconosciuto o più profili compatibili | Verifica l’APN previsto dal tuo piano con il gestore della SIM. |
| Piano con credenziali o restrizioni | Consulta il gestore prima di modificare il contesto Internet. |

L’[elenco dei profili](../src/modem/ApnDirectoryData.inc) riporta i codici di rete e i valori tecnici necessari al riconoscimento automatico.

## Fonti e licenze

- Il [file di esempio degli APN e il registro degli operatori](../licenses/ApnDirectory.txt) provengono da AOSP. Il [generatore](../scripts/generate-apn-directory.py) seleziona i profili abilitati con tipo `default` adatti all’accesso Internet. Scarta credenziali, proxy dati, profili nascosti, vincoli sulla tecnologia radio e nomi di servizio. Due candidati incompatibili per la stessa chiave impediscono la selezione.
- Per usare il solo PLMN occorre un’identità univoca, senza restrizioni né operatori virtuali noti nelle fonti. Le identità basate su IMSI, GID o ICCID restano escluse dalle corrispondenze generiche. Il generatore elenca gli alias italiani in `ITALY`. Per il PLMN 22250 verifica separatamente il profilo Internet senza GID nei [dati GNOME](https://github.com/GNOME/mobile-broadband-provider-info/blob/873ae11bd72214463188ef5d24eccf9f6f18cd66/serviceproviders.xml).
- I dati adattati da AOSP sono distribuiti con licenza Apache 2.0. Il record GNOME è di pubblico dominio. Conserva [licenze e attribuzioni](../licenses/ApnDirectory.txt) insieme alle distribuzioni.

## Aggiornare la tabella

La compilazione ordinaria usa il file già generato. Per confrontarlo con le tre fonti fissate nel generatore, esegui dalla radice del repository con Python 3.9 o successivo e un compilatore C++17 in una shell POSIX.

```sh
python3 scripts/generate-apn-directory.py --check
python3 tests/apn/test_generator.py
build_dir=$(mktemp -d)
c++ -std=c++17 -O2 -Wall -Wextra -Werror -I src/modem tests/apn/test_directory.cpp -o "$build_dir/apn"
"$build_dir/apn"
```

Il generatore controlla lo SHA-256 di ciascuna fonte. Per lavorare senza rete aggiungi `--sources CARTELLA` al primo comando e fornisci i file originali decodificati `apns-full-conf.xml`, `carrier_list.textpb` e `serviceproviders.xml`. Per riscrivere la tabella ometti `--check`. Conserva le fonti grezze fuori dal repository.
