/*
 * CAN_task.h
 *
 *  Created on: Jul 31, 2025
 *      Author: pythonjihyun
 */

#ifndef INC_CAN_TASK_H_
#define INC_CAN_TASK_H_

#include "stm32f4xx_hal.h"
#include "cmsis_os.h"

// UDS 프로토콜
#define UDS_SID_READ_DTC_INFO   0x19  // DTC 읽는 서비스
#define UDS_SID_CLEAR_DIAGNOSTIC_INFO  0x14  // DTC 정보 지우는 서비스

// SID 0x19의 subfunction
#define UDS_SUBFUNC_REPORT_DTC_BY_STATUS_MASK      0x02   // DTC 목록 읽음
#define UDS_SUBFUNC_REPORT_SNAPSHOT_BY_DTC         0x04   // 특정 DTC 발생 시 snapshot 조회 (차량 상태정보)

#define UDS_SUBFUNC_UNUSED						   0x00   // subfunction 없을 때 구조체에 넣을 값
#define CAN_ID_ECU_RESPONSE        				   0x7E8  // ECU가 진단기에게 응답할 때 사용하는 ID
#define DTC_STATUS_CURRENT  				       0x2F

typedef struct {
    uint8_t sid;
    uint8_t subFunction;
} uds_service_t;

#define UDS_POSITIVE_RESPONSE_SID_OFFSET    0x40
#define UDS_NEGATIVE_RESPONSE_SID           0x7F

#define UDS_NRC_SERVICE_NOT_SUPPORTED       0x11  // 요청한 서비스가 지원되지 않음
#define UDS_NRC_SUBFUNCTION_NOT_SUPPORTED   0x12  // 요청한 서브펑션이 지원되지 않음

void CAN_Init(void);
void CAN_RxCallback(CAN_HandleTypeDef *hcan);
void CAN_StartTask(void *argument);

#endif /* INC_CAN_TASK_H_ */
