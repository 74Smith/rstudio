import React from 'react';
import TabPanel, { Tab } from '../comps/TabPanel';
import { IAuditDetails } from '../client/Interface';

interface AuditDetailsProps {
  audit_details: IAuditDetails | null;
}

const AuditDetails: React.FC<AuditDetailsProps> = ({ audit_details }) => {
  if (!audit_details) {
    return <div>No audit details available.</div>;
  }

  const { script_output, environment } = audit_details;

  // Build the "Details" tab
  const tabs: React.ReactElement[] = [];

  const decodeBase64 = (base64String: string): string => {
    const binaryString = atob(base64String); // Decode Base64 to binary string
    const binaryArray = Uint8Array.from(binaryString, char => char.charCodeAt(0));
    return new TextDecoder().decode(binaryArray); // Decode binary to text
  };

  if (script_output.signing) {
    tabs.push(
      <Tab title="Digital Signature" key="digital-signature">
        <div className="audited-job-details-tab">
          <table>
            <tbody>
              <tr>
                <th>Verified</th>
                <td>{script_output.signing.verified ? 'Yes' : 'No'}</td>
              </tr>
              {!script_output.signing.verified && script_output.signing.verification_error && (
                <tr>
                  <th>Verification Error</th>
                  <td>{script_output.signing.verification_error}</td>
                </tr>
              )}
              <tr>
                <th>Algorithm</th>
                <td>{script_output.signing.algorithm}</td>
              </tr>
              <tr>
                <th>Public Key ID</th>
                <td>{script_output.signing.public_key_id}</td>
              </tr>
              <tr>
                <th>Signature</th>
                <td className='audited-job-details-signature'>{script_output.signing.signature}</td>
              </tr>
            </tbody>
          </table>
        </div>
      </Tab>
    );
  }

  if (environment) {
    tabs.push(
      <Tab title="System" key="system">
        <div className="audited-job-details-tab">
          <div>
            <table>
              <tbody>
                <tr>
                  <th>OS</th>
                  <td>{environment.summary.os.name}</td>
                </tr>
                <tr>
                  <th>Kernel</th>
                  <td>{environment.summary.kernel.release}</td>
                </tr>
                <tr>
                  <th>Architecture</th>
                  <td>{environment.summary.kernel.architecture}</td>
                </tr>
                <tr>
                  <th>Locale</th>
                  <td>{environment.summary.locale}</td>
                </tr>
              </tbody>
            </table>
          </div>
        </div>
      </Tab>
    )

    if (environment.summary.python_environment.version.length > 0) {
      tabs.push(
        <Tab title="Python Environment" key="python-environment">
          <div className="audited-job-details-tab">
            <table>
              <tbody>
                <tr>
                  <th>Version</th>
                  <td>{environment.summary.python_environment.version}</td>
                </tr>
                <tr>
                  <th>Packages</th>
                  <td>
                    {environment.summary.python_environment.packages?.map((pkg, index) => (
                      <div key={index}>
                        <span>{pkg.name}={pkg.version}</span>
                      </div>
                    ))}
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </Tab>
      );
    }

    if (environment.summary.r_environment.version.length > 0) {
      tabs.push(
        <Tab title="R Environment" key="r-environment">
          <div className="audited-job-details-tab">
            <table>
              <tbody>
                <tr>
                  <th>Version</th>
                  <td>{environment.summary.r_environment.version}</td>
                </tr>            
                <tr>
                  <th>BLAS</th>
                  <td>{environment.summary.r_environment.blas_lib}</td>
                </tr>
                <tr>
                  <th>LAPACK</th>
                  <td>{environment.summary.r_environment.lapack_lib}</td>
                </tr>
                <tr>
                  <th>Libraries</th>
                  <td>
                    <ul>
                      {environment.summary.r_environment.lib_paths?.map((path, index) => (
                        <li key={index}>{path}</li>
                      ))}
                    </ul>
                  </td>
                </tr>
                <tr>
                  <th>Packages</th>
                  <td>
                    {environment.summary.r_environment.packages?.map((pkg, index) => (
                      <div key={index}>
                        <span>{pkg.name}={pkg.version}</span>
                      </div>
                    ))}
                  </td>
                </tr>
              </tbody>
            </table>
          </div>
        </Tab>
      );
    }
  }

  // Conditionally add the "User Defined Data" tab
  if (script_output.user_defined_data && script_output.user_defined_data.length > 0) {
    tabs.push(
      <Tab title="User Defined Data" key="user-defined-data">
        <div className="audited-job-details-tab">
          <table>
            <tbody>
              {script_output.user_defined_data.map((data, index) => (
                <tr key={index}>
                  <th>{data.file_name}</th>
                  <td>{decodeBase64(data.file_contents)}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </Tab>
    );
  }

  return (
    <div>
      <div className="audited-job-header">
        <h3>Audit Details</h3>
      </div>
      <div className="audited-job-details">
        <TabPanel>{tabs}</TabPanel>
      </div>
    </div>
  );
};

interface DownloadAuditDetailsButtonProps extends React.HTMLProps<HTMLDivElement> {
  auditedJobId: string;
}

export const DownloadAuditDetailsButton: React.FC<DownloadAuditDetailsButtonProps> = ({ auditedJobId, ...props }) => {
  const handleDownload = async () => {
    try {
      // Fetch the CSRF token from the meta tag
      const token = document.querySelector('meta[name="rs-csrf-token"]')?.getAttribute('content');

      if (!token) {
        console.error('CSRF token not found');
        return 
      }

      const response = await fetch(`/job_launcher_rpc/download_audited_job_details`, {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
          'Accept': 'application/octet-stream',
          'X-Rs-Csrf-Token': token,
        },
        body: JSON.stringify({ method: 'download_audited_job_details', params: [ auditedJobId ]}),
      });

      if (!response.ok) {
        throw new Error('Failed to download audited job details');
      }

      const blob = await response.blob();
      const url = window.URL.createObjectURL(blob);
      const a = document.createElement('a');
      a.href = url;
      a.download = `audited_job_details_${auditedJobId}.zip`;
      document.body.appendChild(a);
      a.click();
      a.remove();
      window.URL.revokeObjectURL(url);
    } catch (error) {
      console.error('Error downloading audited job details:', error);
    }
  };

  return (
    <div id="audited-job-download" {...props}>
      <button className="btn-default btn" onClick={handleDownload}>
      Download Audit Details
      </button>
    </div>
  );
};

export default AuditDetails;