#include "Button.h"
#include "millisDelay.h"
#include "DebugLog.h"

#define ON          HIGH
#define FLOATING    LOW

#define ROUTE_WIRES_TO_INTERCOM LOW
#define ROUTE_WIRES_TO_RING     HIGH

enum class CallState
{
    CALL,
    ANSWER
};

enum class DoorRequestState
{
    NONE,
    OPEN
};

enum class Stare
{
    SUNA_RING,
    RASPUNS,
    VORBESTE,
    ASCULTA,
    AUTO_DESCHIDE_USA
};

Stare stareaCurenta;

const uint8_t o_pinOctocuplor_scoate_12_prin_2k2_pe_data = 3;
const uint8_t o_pinOctocuplor_scoate_12_direct_pe_data = 4;
const uint8_t o_pin_octocuplor_releu = 2;
const uint8_t i_pin_detectie_answer_call = 7;
const uint8_t o_pin_send_call_notification_to_phone = 6; // am legat pe dos // la asta nou e 6 cu 5 inversat
const uint8_t i_pin_comanda_deschide_usa = 5;
const uint8_t i_pin_auto_unlock = 8;
const uint8_t o_pin_octocuplor_vcc = 9;

const uint8_t o_CD74HCT4053_s0 = A0;
const uint8_t o_CD74HCT4053_s1 = A1;
const uint8_t o_CD74HCT4053_s2 = A2;




// Timer folosit pentru a dezactiva notificarea de call incoming 
millisDelay notificaRingTimer;

// Timer folosit pentru a face switch la 5secunde intre vorbit/ascultat
millisDelay schimbaDirectiaAudioTimer;

unsigned long answerLowStartTime = 0;
bool answerTimerRunning = false;


void setup()
{

    pinMode(o_pin_octocuplor_vcc, OUTPUT);
    digitalWrite(o_pin_octocuplor_vcc, HIGH);

    Serial.begin(9600);

    LOG_SET_LEVEL(DebugLogLevel::LVL_TRACE);
    LOG_INFO("Setup Begin");

    // As soon as device is powered on -> send notification to phone
    pinMode(o_pin_send_call_notification_to_phone, OUTPUT);



    // Comanda AVP 12v prin 2k2
    pinMode(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, OUTPUT);
    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, FLOATING);

    // Comanda AVP 12v pe direct 
    pinMode(o_pinOctocuplor_scoate_12_direct_pe_data, OUTPUT);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);

    // Releu care ruteaza firele spre intercom sau spre ring (actioneaza releu)
    pinMode(o_pin_octocuplor_releu, OUTPUT);
    digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_INTERCOM);

    pinMode(o_CD74HCT4053_s0, OUTPUT);
    pinMode(o_CD74HCT4053_s1, OUTPUT);
    pinMode(o_CD74HCT4053_s2, OUTPUT);
    digitalWrite(o_CD74HCT4053_s0, LOW);
    digitalWrite(o_CD74HCT4053_s1, LOW);
    digitalWrite(o_CD74HCT4053_s2, HIGH);


    // Citeste iesirea din octocuplor. Cand raspunzi -> led se inchide la masa -> fototranzistor ia GND
    pinMode(i_pin_detectie_answer_call, INPUT_PULLUP);

    // Direct din ring. Pune la GND firul cand se da comanda de deschis usa
    pinMode(i_pin_comanda_deschide_usa, INPUT_PULLUP);

    // Autounlock logic.
    pinMode(i_pin_auto_unlock, INPUT_PULLUP);

    if (digitalRead(i_pin_auto_unlock) == LOW)
    {
        LOG_TRACE("Direct Open Door");

        // Switch wires to ring
        digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_RING);

        // Implementation for directly opening the door
        // Switch to talking mode
        digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, ON);
        digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
        delay(200);
        
        //Switch back to listening mode
        digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, FLOATING);
        digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
        delay(150);

        //Open door
        digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, ON);
        delay(3000);
        digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);


        // Switch wires back to intercom
        digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_INTERCOM);

        while (1)
        {
            LOG_ERROR("Waiting for cutoff power!");
            delay(5000);
        }
    }
    else
    {
        stareaCurenta = Stare::SUNA_RING;
    }

    if (getDoorRequestStatus() == DoorRequestState::OPEN)
    {
        stareaCurenta = Stare::AUTO_DESCHIDE_USA;
    }

    digitalWrite(o_pin_send_call_notification_to_phone, HIGH);
    notificaRingTimer.start(5000); // stop after 1 second

    delay(1500);
}

CallState getCallStatus()
{
    bool isLow = (digitalRead(i_pin_detectie_answer_call) == LOW);

    if (isLow)
    {
        LOG_TRACE("IS LOW");

        if (!answerTimerRunning)
        {
            answerTimerRunning = true;
            answerLowStartTime = millis();
        }
        else
        {
            if (millis() - answerLowStartTime >= 750)
            {
                LOG_TRACE("ANSWER confirmed after 1s LOW");
                return CallState::ANSWER;
            }
        }
    }
    else
    {

        // reset dacă semnalul nu mai e LOW
        answerTimerRunning = false;
    }

    return CallState::CALL;
}

DoorRequestState getDoorRequestStatus()
{
    /**
    ---- door request status se poate folosi si cand nu raspunzi la telefon.

    in setare la ring pot isa ii dai cat sa dea comanda de open dor. as zice ca putem face ceva gen while pin is request open -> open dor adica tine apasat pe butonul de deschide cat timp vine LOW pinul
    */
    return digitalRead(i_pin_comanda_deschide_usa) ? DoorRequestState::NONE : DoorRequestState::OPEN;
}

void listen()
{
    LOG_TRACE("Changed to LISTENING mode");

    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, FLOATING);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
}

void talk()
{
    LOG_TRACE("Changed to TALKING mode");

    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, ON);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
}

void directOpenDoor()
{
    LOG_TRACE("Direct Open Door");

    // Switch wires to ring
    digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_RING);

    // Implementation for directly opening the door
    // Switch to talking mode
    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, ON);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
    delay(200);
    
    //Switch back to listening mode
    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, FLOATING);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
    delay(150);

    //Open door
    openDoor();

    // Switch wires back to intercom
    digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_INTERCOM);

    while (1)
    {
        LOG_ERROR("Waiting for cutoff power!");
        delay(5000);
    }

}

void openDoor()
{
    unsigned long startTime = millis();
    const unsigned long maxOpenTime = 10000;

    digitalWrite(o_pinOctocuplor_scoate_12_prin_2k2_pe_data, FLOATING);
    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, ON);

    while (getDoorRequestStatus() == DoorRequestState::OPEN)
    {
        if (millis() - startTime > maxOpenTime)
        {
            LOG_ERROR("Door open timeout.");
            break;
        }
    }

    digitalWrite(o_pinOctocuplor_scoate_12_direct_pe_data, FLOATING);
    LOG_TRACE("Door command released or timeout reached.");
}

void loop() {

    if (notificaRingTimer.justFinished())
    {
        LOG_TRACE("notificaRingTimer expired");
        digitalWrite(o_pin_send_call_notification_to_phone, LOW);
    }


    switch (stareaCurenta)
    {
    //Starea in care suna ring-ul, cand ring-ul trimite confirmarea ca apelul a fost "preluat", trecem la starea urmatoare.
    case Stare::SUNA_RING:
    {
        if (getCallStatus() == CallState::ANSWER)
        {
            LOG_TRACE("[STATE - SUNA_RING] S-a raspuns la telefon.");
            digitalWrite(o_pin_octocuplor_vcc, LOW);

            stareaCurenta = Stare::RASPUNS;
        }

        if (getDoorRequestStatus() == DoorRequestState::OPEN)
        {
            stareaCurenta = Stare::AUTO_DESCHIDE_USA;
        }

        break;
    }

    //(Stare de tranzitie) Am primit confirmarea ca apelul a fost preluat, procesam apelul
    case Stare::RASPUNS:
    {
        digitalWrite(o_CD74HCT4053_s2, LOW);

        LOG_TRACE("[STATE - SUNA_RING] Route wires to ring");
        digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_RING);

        talk();

        schimbaDirectiaAudioTimer.start(5000);
        stareaCurenta = Stare::VORBESTE;
        break;
    }

    // Starea in care stam atat timp cat se "vorbeste", logica de schimbat la 5 secunde se face in functia SchimbaDirectiaAudio apelata anterior si reactivata din interiorul ei.
    // Atunci cand din ring se da comanda de deschidere usa, trecem la starea urmatoare
    case Stare::VORBESTE:
    {
        if (getDoorRequestStatus() == DoorRequestState::OPEN)
        {
            LOG_TRACE("[STATE - VORBESTE] deschide usa.");

            LOG_TRACE("[STATE - VORBESTE] Route wires to ring");
            digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_RING);

            openDoor();

            LOG_TRACE("[STATE - VORBESTE] Route wires to intercom");
            digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_INTERCOM);

            while (1)
            {
                LOG_ERROR("Waiting for cutoff power!");
                delay(5000);
            }
        }
        else
        {
            if (schimbaDirectiaAudioTimer.justFinished())
            {
                LOG_INFO("Timer finished. Sunt in vorbeste -> ma duc in asculta");

                listen();

                schimbaDirectiaAudioTimer.start(5000);
                stareaCurenta = Stare::ASCULTA;
            }
        }
        break;
    }

    //(Stare inrermediara) Actiunea prin care deschidem usa.
    case Stare::ASCULTA:
    {
        if (getDoorRequestStatus() == DoorRequestState::OPEN)
        {
            LOG_TRACE("[STATE - ASCULTA] S-a dat deschide usa.");

            LOG_TRACE("[STATE - ASCULTA] Route wires to ring");
            digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_RING);

            openDoor();

            LOG_TRACE("[STATE - ASCULTA] Route wires to intercom");
            digitalWrite(o_pin_octocuplor_releu, ROUTE_WIRES_TO_INTERCOM);

            while (1)
            {
                LOG_ERROR("Waiting for cutoff power!");
                delay(5000);
            }
        }
        else
        {
            if (schimbaDirectiaAudioTimer.justFinished())
            {
                LOG_INFO("Timer finished. Sunt in asculta -> ma duc in vorbeste");

                talk();

                schimbaDirectiaAudioTimer.start(5000);
                stareaCurenta = Stare::VORBESTE;
            }
        }

        break;
    }
    case Stare::AUTO_DESCHIDE_USA:
    {
        directOpenDoor();
        break;
    }
    }
}
