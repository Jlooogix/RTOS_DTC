/*
 * CAN_task.c
 *
 *  Created on: Jul 31, 2025
 *      Author: pythonjihyun
 */
#include "CAN_task.h"
#include "cmsis_os.h"
#include "main.h"
#include "eeprom_25lc256.h"

extern CAN_HandleTypeDef hcan1;
extern osMessageQueueId_t CanQueueHandle;
extern osMutexId_t CommMutexHandleHandle;
extern DTC_Table_t DTC_Table;
extern osMutexId_t eepromMutexHandle;


static CAN_RxHeaderTypeDef RxHeader;
static uint8_t RxData[8];

void CAN_Init(void) {
    HAL_CAN_Start(&hcan1);
    HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);
}

// 인터럽트 콜백 -> 수신 데이터 큐에 넣기
void CAN_RxCallback(CAN_HandleTypeDef *hcan) {
    HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &RxHeader, RxData);
    osMessageQueuePut(CanQueueHandle, RxData, 0, 0);
}

// CAN 응답 전송 함수
void Process_CAN_Response(uint8_t *data) {
    CAN_TxHeaderTypeDef TxHeader;
    uint32_t TxMailbox;
    uint8_t TxData[8] = {0};

    // UDS CAN 프레임 파싱 (두 번째 바이트: SID, 세 번째 바이트: Subfunction)
    uds_service_t received_service;
    received_service.sid = data[1];
    received_service.subFunction = data[2];

    // CAN 응답 메시지 기본 설정
    TxHeader.StdId = CAN_ID_ECU_RESPONSE; 		// 응답 메시지의 CAN ID를 0x7E8로 설정
    TxHeader.IDE = CAN_ID_STD; 		 // 표준 CAN ID를 사용하겠다고 설정
    TxHeader.RTR = CAN_RTR_DATA;
    TxHeader.DLC = 8;				// CAN 데이터 필드의 길이를 8바이트로 설정

    switch (received_service.sid) {
        case UDS_SID_READ_DTC_INFO: { // 서비스 0x19: DTC 정보 읽기 요청
            switch (received_service.subFunction) {
                case UDS_SUBFUNC_REPORT_DTC_BY_STATUS_MASK: { // subfunction 0x02: DTC 목록 읽기
                    TxData[1] = received_service.sid + UDS_POSITIVE_RESPONSE_SID_OFFSET; // 응답 SID를 0x59로 설정(0x19 + 0x40)
                    TxData[2] = received_service.subFunction; // 요청 서브펑션 확인

                    if (DTC_Table.active) {
                        TxData[0] = 6; // 응답 데이터 길이 6바이트
                        // TxData[3], TxData[4], TxData[5] --> DTC코드를 3바이트 UDS 형식에 맞춰 잘라서 저장
                        TxData[3] = (DTC_Table.DTC_Code >> 8) & 0xFF;
                        TxData[4] = DTC_Table.DTC_Code & 0xFF;
                        TxData[5] = 0x00;
                        // DTC의 상태를 나타내는 비트마스크.
                        TxData[6] = DTC_STATUS_CURRENT;  // 일반적인 값
                    } else {
                        // 활성화된 DTC가 없음
                        TxData[0] = 2; // 응답 데이터 길이: 2바이트
                    }
                    break;
                }
                case UDS_SUBFUNC_REPORT_SNAPSHOT_BY_DTC: // 서브펑션 0x04: 스냅샷 조회
                default: { // 지원하지 않는 서브펑션
                        TxData[0] = 3; // 응답 데이터 길이
                        TxData[1] = UDS_NEGATIVE_RESPONSE_SID;
                        TxData[2] = received_service.sid; // 원래 요청했던 SID
                        TxData[3] = UDS_NRC_SUBFUNCTION_NOT_SUPPORTED;
                        break;
               }
            }
            break;
        }

        case UDS_SID_CLEAR_DIAGNOSTIC_INFO: { // 서비스 0x14: DTC 정보 지우기 요청
            // DTC 삭제 로직
            DTC_Table.active = 0;
            // EEPROM 쓰기 전 뮤텍스 사용
            osMutexAcquire(eepromMutexHandle, osWaitForever);
            EEPROM_WriteDTC();
            osMutexRelease(eepromMutexHandle);

            // 긍정 응답 준비
            TxData[0] = 1; // 응답 데이터 길이
            TxData[1] = received_service.sid + UDS_POSITIVE_RESPONSE_SID_OFFSET; // 응답 SID: 0x54
            break;
        }
        default: { // 지원하지 않는 서비스
            TxData[0] = 3; // 응답 데이터 길이
            TxData[1] = UDS_NEGATIVE_RESPONSE_SID;
            TxData[2] = received_service.sid; // 원래 요청했던 SID
            TxData[3] = UDS_NRC_SERVICE_NOT_SUPPORTED;
            break;
        }
    }

    HAL_CAN_AddTxMessage(&hcan1, &TxHeader, TxData, &TxMailbox);
}

// CAN Task
void CAN_StartTask(void *argument) {
    uint8_t rxBuf[8];
    for(;;) {
        if (osMessageQueueGet(CanQueueHandle, rxBuf, NULL, osWaitForever) == osOK) {
            osMutexAcquire(CommMutexHandleHandle, osWaitForever);
            Process_CAN_Response(rxBuf);
            osMutexRelease(CommMutexHandleHandle);
        }
        osDelay(10);
    }
}


